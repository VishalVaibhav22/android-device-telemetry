package com.vishal.droidscope;

import android.app.Activity;
import android.os.Bundle;
import android.widget.TextView;

public class MainActivity extends Activity {

    private static final int CAPACITY_PER_SOURCE = 3000;

    private long engineHandle;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        engineHandle = NativeEngine.nativeInit(CAPACITY_PER_SOURCE);

        TextView statusText = findViewById(R.id.statusText);
        statusText.setText("Native library loaded\nEngine handle: 0x" + Long.toHexString(engineHandle));
    }

    @Override
    protected void onDestroy() {
        NativeEngine.nativeDestroy(engineHandle);
        engineHandle = 0;
        super.onDestroy();
    }
}
