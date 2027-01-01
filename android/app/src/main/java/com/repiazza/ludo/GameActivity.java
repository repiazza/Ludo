package com.repiazza.ludo;

import android.app.NativeActivity;
import android.os.*;
import android.view.WindowManager;

public final class GameActivity extends NativeActivity {
    @Override protected void onCreate(Bundle state) {
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams p = getWindow().getAttributes();
            p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER;
            getWindow().setAttributes(p);
        }
        super.onCreate(state);
    }
}
