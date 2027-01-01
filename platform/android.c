#include <android_native_app_glue.h>
#include <android/log.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/stat.h>
#include "raylib.h"

extern struct android_app *GetAndroidApp(void);
static int giDiscard = 2;
static int giDown;
static Vector2 gvPoint;
static Camera2D gstView;

/* Window metrics are published on layout, never via JNI during rendering. */
typedef struct { int w, h, left, right, bottom; } SAFE_AREA;
static SAFE_AREA gstArea;
static pthread_mutex_t gstLock = PTHREAD_MUTEX_INITIALIZER;

JNIEXPORT void JNICALL Java_com_repiazza_ludo_GameActivity_setSafeArea(
  JNIEnv *env, jclass cls, jint w, jint h, jint left, jint right, jint bottom)
{
  SAFE_AREA area = {w, h, left, right, bottom};
  pthread_mutex_lock(&gstLock);
  gstArea = area;
  pthread_mutex_unlock(&gstLock);
}

/* All game hooks run on the native glue thread, including polling in EndDrawing. */
void LudoSuspend(void)
{
  giDiscard = 2;
  giDown = 0;
}

void LudoDown(float x, float y, int w, int h)
{
  if (giDown || giDiscard || w <= 0 || h <= 0) return;
  gvPoint.x = (x - gstView.offset.x)/gstView.zoom;
  gvPoint.y = (y - gstView.offset.y)/gstView.zoom;
  giDown = gvPoint.x >= 0 && gvPoint.x < 980 && gvPoint.y >= 0 && gvPoint.y < 750;
}

Camera2D stLudoView(void)
{
  float w = GetScreenWidth(), h = GetScreenHeight();
  SAFE_AREA area;
  float left = 0;
  pthread_mutex_lock(&gstLock);
  area = gstArea;
  pthread_mutex_unlock(&gstLock);
  /* Some surfaces already exclude system bars. Do not inset those twice. */
  if (w == area.w && w > area.left + area.right) {
    left = area.left;
    w -= area.left + area.right;
  }
  if (h == area.h && h > area.bottom) h -= area.bottom;
  gstView.zoom = w/980 < h/750 ? w/980 : h/750;
  gstView.offset.x = left + (w - 980*gstView.zoom)/2;
  gstView.offset.y = (h - 750*gstView.zoom)/2;
  return gstView;
}

float fLudoDelta(void)
{
  if (giDiscard) {
    giDiscard--;
    return 0;
  }
#ifdef LUDO_SIMULATION
  /* Separate CI package: exercise all turn states without waiting 30 s. */
  return 31.0f;
#else
  return GetFrameTime();
#endif
}

int iLudoTouch(int key)
{
  if (!giDown || gvPoint.x < 750) return 0;
  return key == KEY_SPACE ? gvPoint.y >= 210 && gvPoint.y < 400 :
    gvPoint.y >= 390 && gvPoint.y < 450;
}

Vector2 vLudoPoint(void) { return gvPoint; }
int iLudoDown(void) { return giDown; }
void vLudoClear(void) { giDown = 0; }

int iLudoDirectory(char *path, int size)
{
  const char *base = GetAndroidApp()->activity->internalDataPath;
  int n;
  struct stat s;
  if (!base || *base != '/') return 0;
  n = snprintf(path, size, "%s/reports/", base);
  return n > 0 && n < size && (mkdir(path,0700)==0 || errno==EEXIST)
    && stat(path,&s)==0 && S_ISDIR(s.st_mode);
}

/* Avoid dropping whole strokes of the 10-pixel bitmap font on small screens. */
void vHudText(const char *text, int x, int y, int size, Color color)
{
  Vector2 pos;
  float height, width;
  if (gstView.zoom >= 0.7f || size >= 24) {
    DrawText(text, x, y, size, color);
    return;
  }
  height = 10.0f / gstView.zoom;
  if (height < size) height = size;
  if (height > 25) height = 25;
  width = MeasureTextEx(GetFontDefault(), text, height, 1).x;
  if (width > 210) {
    height *= 210 / width;
    width = 210;
  }
  pos.x = x + width > 973 ? 973 - width : x;
  pos.y = y + (size - height)/2;
  DrawTextEx(GetFontDefault(), text, pos, height, 1, color);
}
