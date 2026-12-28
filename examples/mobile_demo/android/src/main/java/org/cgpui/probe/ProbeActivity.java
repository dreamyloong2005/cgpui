package org.cgpui.probe;

import android.app.Activity;
import android.os.Build;
import android.os.Bundle;
import android.system.Os;
import android.system.OsConstants;
import android.util.Log;
import android.view.Gravity;
import android.widget.TextView;

public final class ProbeActivity extends Activity {
    static {
        System.loadLibrary("cgpui_mobile_probe");
    }

    private static native int runProbe();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        int status = runProbe();
        TextView label = new TextView(this);
        label.setGravity(Gravity.CENTER);
        label.setText("CGPUI core: " + (status == 0 ? "OK" : "error " + status));
        setContentView(label);
        Log.i("CGPUIProbe", "run=" + getIntent().getIntExtra("probeRun", 0)
                + " status=" + status + " api=" + Build.VERSION.SDK_INT
                + " arch=" + System.getProperty("os.arch")
                + " page=" + Os.sysconf(OsConstants._SC_PAGESIZE));
    }
}
