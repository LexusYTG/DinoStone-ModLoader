package ark.modloader;

import android.app.*;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.*;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.OpenableColumns;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;
import java.util.zip.*;

public class LauncherActivity extends Activity {
    static { System.loadLibrary("modloader"); }
    private static final int MOD = 1, ZIP = 2, DIR = 3;
    private static final int GREEN = 0xFF3E9B4F, GREY = 0xFF3A4540, AMBER = 0xFFD98E2B, RED = 0xFFB8403A;
    private Uri source;
    private int sourceType;
    private boolean importing, inMods;
    private ProgressBar bar;
    private TextView status;
    private long done, total, start, lastUi;

    @Override protected void onCreate(Bundle b) {
        Console.install(this);
        setTheme(android.R.style.Theme_Material_NoActionBar);
        super.onCreate(b);
        home();
    }

    // ---------- Pantallas ----------

    private void home() {
        inMods = false;
        if (hasObbs()) menu(); else setup();
    }

    private void setup() {
        LinearLayout p = page("📦  Faltan los archivos del juego", "Elegí de dónde sacar los dos OBB (main y patch).");
        LinearLayout row = row(p);
        card(row, "🗜  Desde .zip", sourceType == ZIP ? GREEN : GREY, () -> pick(ZIP));
        card(row, "📁  Desde carpeta", sourceType == DIR ? GREEN : GREY, () -> pick(DIR));
        text(p, "ZIP: los dos .obb sueltos, sin subcarpetas y preferentemente sin compresión.\n"
              + "Carpeta: abrí la que contiene los dos .obb y tocá “Usar esta carpeta”.", 13, 0xFFB7C4BC);
        Button go = button("IMPORTAR AHORA", source != null ? AMBER : GREY, this::importObbs);
        go.setEnabled(source != null);
        p.addView(go, params(-1, 56, 0));
    }

    private void menu() {
        LinearLayout p = page("🦖  ARK Mod Loader", active().isEmpty() ? "Sin mods activos" : "Activos: " + String.join(", ", active()));
        LinearLayout row = row(p);
        card(row, "▶  JUGAR", GREEN, this::play);
        card(row, "🧩  MODS", GREY, this::mods);
    }

    private void mods() {
        inMods = true;
        LinearLayout p = page("🧩  Mods", "Tocá los mods para activarlos o quitarlos.");
        p.addView(button("＋  Importar mod (.zip)", AMBER, () -> pick(MOD)), params(-1, 52, 0));
        java.util.List<String> current = active();
        option(p, "Sin mods", current.isEmpty(), null);
        File[] list = modsDir().listFiles(File::isDirectory);
        if (list != null) for (File m : list)
            modRow(p, m.getName(), current.contains(m.getName()));
        p.addView(button("←  Volver", GREY, this::home), params(-1, 48, 0));
    }

    private void modRow(LinearLayout p, String name, boolean on) {
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.addView(button((on ? "✔  " : "") + name, on ? GREEN : GREY, () -> {
            java.util.List<String> list = active();
            if (!list.remove(name)) list.add(name);
            saveActive(list);
            mods();
        }), new LinearLayout.LayoutParams(0, -1, 1f));
        row.addView(button("✕", RED, () -> new android.app.AlertDialog.Builder(this)
            .setTitle("Borrar mod")
            .setMessage("¿Borrar \"" + name + "\" del juego?")
            .setPositiveButton("Borrar", (d, w) -> {
                ModFiles.wipe(new File(modsDir(), name));
                new File(modsDir(), name).delete();
                java.util.List<String> list = active();
                if (list.remove(name)) saveActive(list);
                mods();
            })
            .setNegativeButton("Cancelar", null)
            .show()), new LinearLayout.LayoutParams(-2, -1));
        p.addView(row, params(-1, 48, 0));
    }

    private void option(LinearLayout p, String label, boolean on, String mod) {
        p.addView(button((on ? "✔  " : "") + label, on ? GREEN : GREY, () -> {
            if (mod == null) activeFile().delete();
            else try (FileWriter w = new FileWriter(activeFile())) { w.write(mod); }
            catch (IOException e) { alert(e.getMessage()); }
            mods();
        }), params(-1, 48, 0));
    }

    @Override public void onBackPressed() {
        if (importing) return;
        if (inMods) home(); else super.onBackPressed();
    }

    // ---------- Componentes ----------

    private int dp(int v) { return Math.round(v * getResources().getDisplayMetrics().density); }

    private LinearLayout page(String title, String subtitle) {
        LinearLayout p = new LinearLayout(this);
        p.setOrientation(LinearLayout.VERTICAL);
        p.setPadding(dp(32), dp(20), dp(32), dp(20));
        text(p, title, 26, Color.WHITE);
        text(p, subtitle, 15, 0xFFB7C4BC);
        ScrollView s = new ScrollView(this);
        s.setFillViewport(true);
        s.setBackground(new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{0xFF0D1512, 0xFF1D3A2A, 0xFF2B2A17}));
        s.addView(p);
        setContentView(s);
        return p;
    }

    private TextView text(LinearLayout p, String value, int size, int color) {
        TextView t = new TextView(this);
        t.setText(value);
        t.setTextSize(size);
        t.setTextColor(color);
        t.setGravity(Gravity.CENTER);
        p.addView(t, params(-1, -2, 0));
        return t;
    }

    private Button button(String label, int color, Runnable action) {
        Button b = new Button(this);
        b.setText(label);
        b.setTextColor(Color.WHITE);
        b.setTextSize(16);
        b.setAllCaps(false);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(color);
        bg.setCornerRadius(dp(14));
        b.setBackground(bg);
        b.setOnClickListener(v -> action.run());
        return b;
    }

    private LinearLayout.LayoutParams params(int w, int h, float weight) {
        LinearLayout.LayoutParams l = new LinearLayout.LayoutParams(w, h > 0 ? dp(h) : h, weight);
        l.setMargins(dp(6), dp(6), dp(6), dp(6));
        return l;
    }

    private LinearLayout row(LinearLayout p) {
        LinearLayout r = new LinearLayout(this);
        p.addView(r, params(-1, -2, 0));
        return r;
    }

    private void card(LinearLayout row, String label, int color, Runnable action) {
        Button b = button(label, color, action);
        b.setTextSize(22);
        row.addView(b, params(0, 110, 1));
    }

    private void alert(String message) {
        new AlertDialog.Builder(this).setMessage(message).setPositiveButton("OK", null).show();
    }

    // ---------- Selección ----------

    private void pick(int type) {
        Intent i = new Intent(type == DIR ? Intent.ACTION_OPEN_DOCUMENT_TREE : Intent.ACTION_OPEN_DOCUMENT);
        if (type != DIR) i.addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
        startActivityForResult(i, type);
    }

    @Override protected void onActivityResult(int code, int result, Intent data) {
        if (result != RESULT_OK || data == null) return;
        if (code == MOD) {
            importMod(data.getData());
        } else {
            source = data.getData();
            sourceType = code;
            setup();
        }
    }

    // ---------- Importación ----------

    private interface Job { void run() throws Exception; }

    private void runImport(String title, Job job) {
        importing = true;
        LinearLayout p = page(title, "No cierres la app.");
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(1000);
        p.addView(bar, params(-1, 24, 0));
        status = text(p, "Preparando…", 15, Color.WHITE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        done = 0;
        start = SystemClock.elapsedRealtime();
        new Thread(() -> {
            String error = null;
            try { job.run(); } catch (Exception e) { error = e.getMessage(); }
            String failure = error;
            runOnUiThread(() -> {
                importing = false;
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                if (inMods) mods(); else home();
                if (failure != null) alert("Error: " + failure);
            });
        }).start();
    }

    private void importObbs() {
        Uri uri = source;
        int type = sourceType;
        runImport("Importando OBB", () -> {
            if (type == ZIP) {
                total = size(uri);
                try (ZipInputStream zip = new ZipInputStream(new BufferedInputStream(counted(uri)))) {
                    for (ZipEntry e; (e = zip.getNextEntry()) != null; )
                        if (!e.isDirectory() && isObb(e.getName())) save(zip, e.getName());
                }
            } else {
                Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(uri, DocumentsContract.getTreeDocumentId(uri));
                String[] cols = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_SIZE};
                Map<String, Uri> files = new LinkedHashMap<>();
                total = 0;
                try (Cursor c = getContentResolver().query(children, cols, null, null, null)) {
                    while (c.moveToNext()) if (isObb(c.getString(1))) {
                        files.put(c.getString(1), DocumentsContract.buildDocumentUriUsingTree(uri, c.getString(0)));
                        total += c.getLong(2);
                    }
                }
                for (Map.Entry<String, Uri> f : files.entrySet())
                    try (InputStream in = counted(f.getValue())) { save(in, f.getKey()); }
            }
            if (!hasObbs()) throw new IOException("Faltan main y/o patch .obb de este juego");
        });
    }

    private void importMod(Uri uri) {
        runImport("Importando mod", () -> {
            total = size(uri);
            File dir = new File(modsDir(), name(uri).replaceAll("(?i)\\.zip$", ""));
            if (dir.exists()) throw new IOException("No se pudo instalar: ya hay un mod llamado \"" + dir.getName() + "\". Borralo primero con la ✕.");
            String base = dir.getCanonicalPath() + File.separator;
            try (ZipInputStream zip = new ZipInputStream(new BufferedInputStream(counted(uri)))) {
                for (ZipEntry e; (e = zip.getNextEntry()) != null; ) {
                    File out = new File(dir, e.getName());
                    if (e.isDirectory() || !out.getCanonicalPath().startsWith(base)) continue;
                    out.getParentFile().mkdirs();
                    copy(zip, out);
                }
            }
            ModFiles.flatten(dir);
        });
    }

    // Cuenta los bytes leídos del origen para la barra
    private InputStream counted(Uri uri) throws IOException {
        return new FilterInputStream(getContentResolver().openInputStream(uri)) {
            @Override public int read(byte[] b, int off, int len) throws IOException {
                int n = super.read(b, off, len);
                if (n > 0) progress(n);
                return n;
            }
        };
    }

    private void progress(int n) {
        done += n;
        long now = SystemClock.elapsedRealtime();
        if (now - lastUi < 250) return;
        lastUi = now;
        long copied = done;
        double speed = copied / 1048576.0 / Math.max(0.001, (now - start) / 1000.0);
        String msg = String.format(Locale.US, "%d / %d MB  ·  %.1f MB/s  ·  faltan %d s",
                copied >> 20, total >> 20, speed, (long) (Math.max(0, total - copied) / 1048576.0 / Math.max(0.1, speed)));
        runOnUiThread(() -> {
            bar.setProgress((int) (copied * 1000 / Math.max(1, total)));
            status.setText(msg);
        });
    }

    private void save(InputStream in, String name) throws IOException {
        File tmp = new File(getObbDir(), name + ".tmp");
        try {
            copy(in, tmp);
            if (!tmp.renameTo(new File(getObbDir(), name))) throw new IOException("No se pudo guardar " + name);
        } finally { tmp.delete(); }
    }

    private void copy(InputStream in, File out) throws IOException {
        try (OutputStream os = new FileOutputStream(out)) {
            byte[] buf = new byte[1 << 20];
            for (int n; (n = in.read(buf)) > 0; ) os.write(buf, 0, n);
        }
    }

    // ---------- Datos ----------

    private boolean isObb(String name) {
        return name.matches("(main|patch)\\.\\d+\\." + java.util.regex.Pattern.quote(getPackageName()) + "\\.obb");
    }

    private boolean hasObbs() {
        boolean main = false, patch = false;
        String[] names = getObbDir().list();
        if (names != null) for (String n : names) if (isObb(n)) {
            if (n.startsWith("main")) main = true; else patch = true;
        }
        return main && patch;
    }

    private String query(Uri uri, String column) {
        try (Cursor c = getContentResolver().query(uri, new String[]{column}, null, null, null)) {
            c.moveToFirst();
            return c.getString(0);
        }
    }
    private String name(Uri uri) { return query(uri, OpenableColumns.DISPLAY_NAME); }
    private long size(Uri uri) { return Long.parseLong(query(uri, OpenableColumns.SIZE)); }

    private File modsDir() {
        File d = new File(getFilesDir(), "mods");
        d.mkdirs();
        return d;
    }
    private File activeFile() { return new File(getFilesDir(), "active_mod.txt"); }
    private java.util.List<String> active() {
        java.util.List<String> list = new java.util.ArrayList<>();
        try (BufferedReader r = new BufferedReader(new FileReader(activeFile()))) {
            for (String x; (x = r.readLine()) != null; ) if (!x.isEmpty()) list.add(x);
        } catch (IOException e) {}
        return list;
    }
    private void saveActive(java.util.List<String> list) {
        try (FileWriter w = new FileWriter(activeFile())) { for (String x : list) w.write(x + "\n"); }
        catch (IOException e) { alert(e.getMessage()); }
    }

    private void play() {
        try { startActivity(new Intent().setClassName(this, "com.epicgames.ue4.SplashActivity")); }
        catch (Exception e) { alert("No se pudo abrir el juego: " + e.getMessage()); }
    }
}
