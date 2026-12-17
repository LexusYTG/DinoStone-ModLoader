package ark.modloader;

import android.app.Activity;
import android.graphics.Color;
import android.os.Handler;
import android.os.Looper;
import android.view.Choreographer;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.TextView;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;

final class DebugOverlay {
    private static TextView tv;
    private static boolean on;
    private static int fps, frames;
    private static long last;
    private static File stats;
    private static final Handler H = new Handler(Looper.getMainLooper());

    private static final Choreographer.FrameCallback FC = new Choreographer.FrameCallback() {
        @Override public void doFrame(long ns) {
            if (!on) return;
            frames++;
            if (last == 0) last = ns;
            if (ns - last >= 1000000000L) { fps = frames; frames = 0; last = ns; }
            Choreographer.getInstance().postFrameCallback(this);
        }
    };

    private static final Runnable POLL = new Runnable() {
        @Override public void run() {
            if (!on || tv == null) return;
            String pos = "?", objs = "?", ev = "?";
            try (BufferedReader r = new BufferedReader(new FileReader(stats))) {
                pos = r.readLine(); objs = r.readLine(); ev = r.readLine();
                if ("-1".equals(objs)) objs = "?";
            } catch (Exception e) { }
            tv.setText("FPS " + fps + "\nRAM " + rssMb() + " MB\nPos " + pos + "\nObjs " + objs + " | Ev/s " + ev);
            H.postDelayed(this, 500);
        }
    };

    private static long rssMb() {
        try (BufferedReader r = new BufferedReader(new FileReader("/proc/self/status"))) {
            for (String s; (s = r.readLine()) != null; )
                if (s.startsWith("VmRSS:")) return Long.parseLong(s.replaceAll("[^0-9]", "")) / 1024;
        } catch (Exception e) { }
        return -1;
    }

    static void toggle(Activity a) {
        on = !on;
        Console.send("ark.debug(" + on + ")");
        if (on) {
            stats = new File(a.getFilesDir(), "debug_stats.txt");
            tv = new TextView(a);
            tv.setTextColor(Color.GREEN);
            tv.setTextSize(11);
            tv.setBackgroundColor(0x88000000);
            tv.setPadding(8, 4, 8, 4);
            tv.setClickable(false);
            FrameLayout root = a.findViewById(android.R.id.content);
            root.addView(tv, new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.LEFT));
            frames = 0; last = 0;
            Choreographer.getInstance().postFrameCallback(FC);
            H.post(POLL);
        } else if (tv != null) {
            ((ViewGroup) tv.getParent()).removeView(tv);
            tv = null;
        }
    }
}
