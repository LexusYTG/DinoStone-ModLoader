package ark.modloader;
import android.app.*;
import android.content.DialogInterface;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;
import java.util.zip.*;

public class Saves {
    static void button(final Activity a) {
        Button b = new Button(a);
        b.setText("Partidas");
        b.setOnClickListener(new View.OnClickListener() { public void onClick(View v) { menu(a); } });
        FrameLayout box = new FrameLayout(a);
        box.addView(b, new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.RIGHT));
        a.addContentView(box, new ViewGroup.LayoutParams(-1, -1));
    }

    static File dir() {
        File d = new File("/sdcard/Android/media/com.studiowildcard.wardrumstudios.ark/saves");
        d.mkdirs();
        return d;
    }

    static void menu(final Activity a) {
        final List<String> items = new ArrayList<String>();
        items.add("Exportar partida actual");
        String[] zips = dir().list();
        if (zips != null) for (String z : zips) if (z.endsWith(".zip")) items.add(z);
        new AlertDialog.Builder(a).setTitle("Exportar, o tocar un zip para importar")
            .setItems(items.toArray(new String[0]), new DialogInterface.OnClickListener() {
                public void onClick(DialogInterface d, final int i) {
                    new Thread() { public void run() {
                        String msg;
                        try {
                            if (i == 0) msg = export(a, "partida");
                            else {
                                export(a, "antes-de-importar");
                                restore(a, new File(dir(), items.get(i)));
                                msg = "Partida importada";
                            }
                        } catch (Exception e) { msg = "Error: " + e.getMessage(); }
                        final String m = msg;
                        a.runOnUiThread(new Runnable() { public void run() { Toast.makeText(a, m, Toast.LENGTH_LONG).show(); } });
                    }}.start();
                }
            }).show();
    }

    static File[] roots(Activity a) { return new File[] { a.getFilesDir(), a.getExternalFilesDir(null) }; }

    static String export(Activity a, String name) throws IOException {
        File out = new File(dir(), name + "-" + System.currentTimeMillis() + ".zip");
        int n = 0;
        try (ZipOutputStream z = new ZipOutputStream(new FileOutputStream(out))) {
            File[] r = roots(a);
            for (int i = 0; i < r.length; i++) n += add(z, r[i], r[i], i, false);
        }
        if (n == 0) { out.delete(); throw new IOException("no encontré la carpeta Saved"); }
        return n + " archivos en " + out.getName();
    }

    static int add(ZipOutputStream z, File root, File f, int i, boolean saved) throws IOException {
        if (f == null) return 0;
        if (f.isDirectory()) {
            String s = f.getName();
            if (s.equals("Logs") || s.equals("Crashes")) return 0;
            int n = 0;
            File[] kids = f.listFiles();
            if (kids != null) for (File k : kids) n += add(z, root, k, i, saved || s.equals("Saved"));
            return n;
        }
        if (!saved) return 0;
        z.putNextEntry(new ZipEntry(i + "/" + f.getPath().substring(root.getPath().length() + 1)));
        try (InputStream in = new FileInputStream(f)) { copy(in, z); }
        z.closeEntry();
        return 1;
    }

    static void restore(Activity a, File zip) throws IOException {
        File[] r = roots(a);
        try (ZipFile z = new ZipFile(zip)) {
            for (ZipEntry e : Collections.list(z.entries())) {
                String s = e.getName();
                if (e.isDirectory() || !(s.startsWith("0/") || s.startsWith("1/")) || s.contains("..") || !s.contains("Saved/")) continue;
                File f = new File(r[s.charAt(0) - '0'], s.substring(2));
                f.getParentFile().mkdirs();
                try (InputStream in = z.getInputStream(e); OutputStream o = new FileOutputStream(f)) { copy(in, o); }
            }
        }
    }

    static void copy(InputStream in, OutputStream out) throws IOException {
        byte[] b = new byte[65536];
        for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
    }
}
