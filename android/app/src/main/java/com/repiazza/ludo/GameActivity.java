package com.repiazza.ludo;

import android.app.NativeActivity;
import android.os.*;
import android.view.WindowManager;

public final class GameActivity extends NativeActivity {
    static { System.loadLibrary("ludo"); }
    private static native void setSafeArea(int width, int height, int left, int right, int bottom);

    private void updateSafeArea() {
        if (Build.VERSION.SDK_INT >= 30) {
            android.view.WindowMetrics window = getWindowManager().getCurrentWindowMetrics();
            android.graphics.Insets bars = window.getWindowInsets().getInsetsIgnoringVisibility(
                android.view.WindowInsets.Type.navigationBars() | android.view.WindowInsets.Type.displayCutout());
            setSafeArea(window.getBounds().width(), window.getBounds().height(),
                bars.left, bars.right, bars.bottom);
        }
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) updateSafeArea();
    }

    @Override protected void onCreate(Bundle state) {
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams p = getWindow().getAttributes();
            p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER;
            getWindow().setAttributes(p);
        }
        super.onCreate(state);
        updateSafeArea();
        getWindow().getDecorView().addOnLayoutChangeListener(
            (v,l,t,r,b,ol,ot,or,ob) -> updateSafeArea());
    }
}
