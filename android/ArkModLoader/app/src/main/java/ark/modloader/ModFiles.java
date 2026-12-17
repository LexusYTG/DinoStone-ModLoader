package ark.modloader;

import java.io.File;

final class ModFiles {
    static void wipe(File d) {
        File[] k = d.listFiles();
        if (k != null) for (File f : k) { if (f.isDirectory()) wipe(f); f.delete(); }
    }
    // Si el zip trae una carpeta raíz única, sube su contenido
    static void flatten(File dir) {
        if (new File(dir, "mod.json").exists() || new File(dir, "main.lua").exists()) return;
        File[] subs = dir.listFiles(File::isDirectory);
        if (subs == null || subs.length != 1) return;
        File root = subs[0];
        if (!new File(root, "mod.json").exists() && !new File(root, "main.lua").exists()) return;
        File[] kids = root.listFiles();
        if (kids != null) for (File k : kids) k.renameTo(new File(dir, k.getName()));
        root.delete();
    }
}
