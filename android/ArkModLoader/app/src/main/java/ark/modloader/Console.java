package ark.modloader;
import android.app.*;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.io.*;

public class Console {
    static native void send(String code);
    static boolean installed;

    static void install(final Activity launcher) {
        launcher.getWindow().getDecorView().post(new Runnable() { public void run() {
            Switch s = new Switch(launcher);
            s.setText("For Developers ");
            s.setChecked(launcher.getSharedPreferences("dev", 0).getBoolean("on", false));
            s.setOnCheckedChangeListener(new CompoundButton.OnCheckedChangeListener() {
                public void onCheckedChanged(CompoundButton b, boolean on) {
                    launcher.getSharedPreferences("dev", 0).edit().putBoolean("on", on).apply();
                }
            });
            FrameLayout box = new FrameLayout(launcher);
            box.addView(s, new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.LEFT));
            launcher.addContentView(box, new ViewGroup.LayoutParams(-1, -1));
            Saves.button(launcher);
        }});
        if (installed) return;
        installed = true;
        launcher.getApplication().registerActivityLifecycleCallbacks(new Application.ActivityLifecycleCallbacks() {
            public void onActivityResumed(final Activity a) {
                if (!a.getClass().getName().endsWith("GameActivity")) return;
                if (!a.getSharedPreferences("dev", 0).getBoolean("on", false)) return;
                final View root = a.getWindow().getDecorView();
                if (root.getTag() != null) return;
                root.setTag("console");
                root.postDelayed(new Runnable() { public void run() {
                    Button b = new Button(a);
                    b.setText(">_");
                    b.setOnClickListener(new View.OnClickListener() {
                        public void onClick(View v) { open(a); }
                    });
                    new PopupWindow(b, -2, -2).showAtLocation(root, Gravity.TOP | Gravity.CENTER_HORIZONTAL, 0, 0);
                }}, 3000);
            }
            public void onActivityCreated(Activity a, Bundle b) {}
            public void onActivityStarted(Activity a) {}
            public void onActivityPaused(Activity a) {}
            public void onActivityStopped(Activity a) {}
            public void onActivitySaveInstanceState(Activity a, Bundle b) {}
            public void onActivityDestroyed(Activity a) {}
        });
    }

    static void open(Activity a) {
        LinearLayout l = new LinearLayout(a);
        l.setOrientation(LinearLayout.VERTICAL);
        final EditText in = new EditText(a);
        in.setHint("ark.log('hola')");
        Button go = new Button(a);
        go.setText("Enviar");
        final TextView out = new TextView(a);
        ScrollView sc = new ScrollView(a);
        sc.addView(out);
        l.addView(in);
        l.addView(go);
        Button ed = new Button(a); ed.setText("✎"); ed.setOnClickListener(new View.OnClickListener() { public void onClick(View v) { edit(a); } }); l.addView(ed);
        Button dbg = new Button(a); dbg.setText("🐞"); dbg.setOnClickListener(new View.OnClickListener() { public void onClick(View v) { DebugOverlay.toggle(a); } }); l.addView(dbg);
        l.addView(sc, new LinearLayout.LayoutParams(-1, 300));
        go.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                send(in.getText().toString());
                out.postDelayed(new Runnable() { public void run() { out.setText(tail()); } }, 500);
            }
        });
        out.setText(tail());
        Dialog d = new Dialog(a);
        d.setContentView(l);
        d.getWindow().setGravity(Gravity.TOP);
        d.getWindow().setLayout(-1, -2);
        d.show();
    }

    static void edit(final Activity a) {
        final File file = new File(a.getFilesDir(), "dev.lua");
        final EditText t = new EditText(a);
        t.setGravity(Gravity.TOP);
        t.setMinLines(8);
        try { t.setText(new String(java.nio.file.Files.readAllBytes(file.toPath()), "UTF-8")); } catch (IOException e) {}
        new AlertDialog.Builder(a).setTitle("dev.lua").setView(t)
            .setPositiveButton("Guardar y correr", new android.content.DialogInterface.OnClickListener() {
                public void onClick(android.content.DialogInterface d, int w) {
                    String code = t.getText().toString();
                    try (FileOutputStream o = new FileOutputStream(file)) { o.write(code.getBytes("UTF-8")); } catch (IOException e) {}
                    send(code);
                }
            }).setNegativeButton("Cerrar", null).show();
    }

    static String tail() {
        String s = "";
        try (BufferedReader r = new BufferedReader(new FileReader("/sdcard/Android/media/com.studiowildcard.wardrumstudios.ark/modloader.log"))) {
            for (String x; (x = r.readLine()) != null; ) {
                s += x + "\n";
                if (s.length() > 2000) s = s.substring(s.length() - 2000);
            }
        } catch (IOException e) { return e.toString(); }
        return s;
    }
}
