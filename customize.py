#!/usr/bin/env python3
"""7os Loader changes to VIModLoader (GPL-3.0, by flashierpeak). Run before make."""
import os, re

LOGS = {'"un hueco por enganche"': '"one gap per hook"', '"tiempo: %s, a los %llu ms de abrirse el juego\\n"': '"time: %s, %llu ms after the game opened\\n"', '"el juego sigue abierto, los mods aun no han empezado"': '"game still open, mods have not started yet"', '"sin paquete de fotos\\n"': '"no photo pack\\n"', '"el paquete de fotos esta mal: sigo sin ellas\\n"': '"photo pack is bad: continuing without it\\n"', '"no pude ponerlo"': '"could not install it"', '"no es de los guiones, entrando por datos no se puede"': '"not a script one, cannot enter through data"', '"vigia %d: no pude engancharlo\\n"': '"watcher %d: could not hook it\\n"', '"casilla del mando rara (0x%llx): los botones no se filtran\\n"': '"odd controller slot (0x%llx): buttons are not filtered\\n"', '"el mando ya lo lee otro programa: voy delante y le paso la llamada\\n"': '"another program already reads the controller: going first and passing the call on\\n"', '"reserva: el juego no da %llu KB para %s\\n"': '"reserve: the game will not give %llu KB for %s\\n"', '"reserva: falta una funcion del sistema\\n"': '"reserve: a system function is missing\\n"', '"reserva: al juego le quedan %llu KB de memoria flexible\\n"': '"reserve: the game has %llu KB of flexible memory left\\n"', '"la capa y los mods"': '"the layer and the mods"', '"las DLL grandes"': '"the large DLLs"', '"reserva: sin sitio para la imagen de PC\\n"': '"reserve: no room for the PC image\\n"', '"paso: escribo en el relleno del juego y le pido la memoria (%d)\\n"': '"step: writing in the game padding and asking it for memory (%d)\\n"', '"mientras el juego carga"': '"while the game loads"', '"en el primer dibujo del juego"': '"on the game\'s first draw"', '"reserva: un trozo no quedo ejecutable\\n"': '"reserve: a chunk did not become executable\\n"', '"pagina del codigo del juego: 0x%016llx nivel %d\\n"': '"game code page: 0x%016llx level %d\\n"', '"por datos: el juego empieza en 0x%llx; casillas de los guiones: %s\\n"': '"by data: game starts at 0x%llx; script slots: %s\\n"', '"todo listo para reservar"': '"all ready to reserve"', '"falta algo"': '"something is missing"', '"destino fuera de alcance\\n"': '"target out of range\\n"', '"parche fallo\\n"': '"patch failed\\n"', '"no pude quitar el gancho de dibujo\\n"': '"could not remove the draw hook\\n"', '"no pude, se queda el del juego"': '"could not, the game\'s own stays"', '"la casilla del mando"': '"the controller slot"', '"gancho de dibujo"': '"draw hook"', '"el juego se cerro durante init\\n"': '"the game closed during init\\n"', '"primer dibujo del juego"': '"game\'s first draw"', '"la capa ya esta dentro, a los %llu ms de abrirse el juego: los archivos sueltos se ponen desde ahora\\n"': '"layer already in, %llu ms after the game opened: loose files apply from now on\\n"', '"puesto por datos"': '"installed by data"', '"filas de los mods en los menus: %s\\n"': '"mod rows in the menus: %s\\n"', '"no pude, no se sabra cuando se eligen"': '"could not, selections will not be detected"', '"arrancan los mods"': '"mods starting"', '"no pude arrancar los mods\\n"': '"could not start the mods\\n"', '"fallo al pasar los datos\\n"': '"failed to pass the data\\n"', '"init NO termino: quito el gancho\\n"': '"init did NOT finish: removing the hook\\n"', '"fallo: este host.bin necesita su files.pak en "': '"fail: this host.bin needs its files.pak in "', '": no toco el juego\\n"': '": not touching the game\\n"', '"sigo sin el: el mod no podra leer sus imagenes ni sus ficheros grandes por su cuenta\\n"': '"continuing without it: the mod cannot read its images or large files by itself\\n"', '"fallo: sin memoria para los ficheros de los mods\\n"': '"fail: no memory for the mod files\\n"', '"fallo: host.bin esta incompleto\\n"': '"fail: host.bin is incomplete\\n"', '"fallo: el mod ocupa %llu bytes y caben %u: no toco el juego\\n"': '"fail: the mod takes %llu bytes, max %u: not touching the game\\n"', '"fallo: las DLL grandes ocupan %llu KB y caben %u\\n"': '"fail: large DLLs take %llu KB, max %u\\n"', '"no insisto con este juego\\n"': '"not retrying with this game\\n"', '"memoria reservada"': '"memory reserved"', '"sin esa DLL no hay mod: no toco el juego\\n"': '"no mod without that DLL: not touching the game\\n"', '"alloc 0x%llx para %zu bytes (mem %llu)\\n"': '"alloc 0x%llx for %zu bytes (mem %llu)\\n"', '"no pude preparar la puerta\\n"': '"could not prepare the gate\\n"', '"enganches fuera de alcance\\n"': '"hooks out of range\\n"', '"write del blob fallo\\n"': '"blob write failed\\n"', '"write del trampolin fallo\\n"': '"trampoline write failed\\n"', '"el blob no quedo bien escrito: no lo ejecuto\\n"': '"blob was not written correctly: not running it\\n"', '"el trampolin no quedo bien escrito: no parcheo\\n"': '"trampoline was not written correctly: not patching\\n"', '"el trampolin cambio durante init: no parcheo\\n"': '"trampoline changed during init: not patching\\n"', '"ya lo ve"': '"it sees it now"', '"/data para el juego: %s"': '"/data for the game: %s"', '"/data del juego: %s\\n"': '"game\'s /data: %s\\n"', '"aun en uso, lo quito luego"': '"still in use, will remove it later"', '"mods: falta %s, que necesita: %s\\n"': '"mods: missing %s, needed by: %s\\n"', '"ya estaba"': '"already there"', '"no puedo escribir sus ficheros"': '"cannot write its files"', '"el sistema no lo admite"': '"the system does not allow it"', '"icono del menu: %s"': '"menu icon: %s"', '"solo el nuestro"': '"only ours"', '"repasando todas las aplicaciones"': '"checking all applications"', '"icono del menu: el puerto %d esta cogido, hoy no abrira la pagina\\n"': '"menu icon: port %d is in use, the page will not open today\\n"', '"del juego: no encuentro su carpeta\\n"': '"game: cannot find its folder\\n"', '"mods: %d (%s), %d ficheros en memoria (%zu KB) y %d en el disco, %d fuera, %d imagenes, %d modelos, %llu KB de codigo\\n"': '"mods: %d (%s), %d files in memory (%zu KB) and %d on disk, %d left out, %d images, %d models, %llu KB of code\\n"', '"no puedo leer "': '"cannot read "', '"fallo: "': '"fail: "', '" no es un host.bin\\n"': '" is not a host.bin\\n"', '"fallo: host.bin es de la version %u y este cargador, de la %u: hay que poner %s. No toco el juego\\n"': '"fail: host.bin is version %u and this loader is %u: use %s. Not touching the game\\n"', '"el cargador nuevo"': '"the new loader"', '"un host.bin nuevo"': '"a new host.bin"', '"fallo: host.bin tiene la cabecera rara\\n"': '"fail: host.bin has a bad header\\n"', '"fallo: host.bin no lleva la capa de la %s: no toco el juego\\n"': '"fail: host.bin has no layer for %s: not touching the game\\n"', '"modo desconocido: no hago nada\\n"': '"unknown mode: doing nothing\\n"', '"las casillas de los guiones no tienen lo que se espera: el juego se esta abriendo, o hay otro programa en ellas\\n"': '"script slots do not hold what was expected: the game is still opening, or another program is in them\\n"', '"el prologo de PLAYER_PED_ID no es el esperado\\n"': '"PLAYER_PED_ID prologue is not as expected\\n"', '"el prologo de la lista de dibujo no es el esperado\\n"': '"draw list prologue is not as expected\\n"', '"no hay mods puestos%s\\n"': '"no mods installed%s\\n"', '"carpeta leida"': '"folder read"', '"las casillas de los guiones"': '"the script slots"', '"gancho del turno de los guiones"': '"script tick hook"', '"no pude cambiar las casillas de los guiones\\n"': '"could not change the script slots\\n"', '"host instalado por datos: pid %d base 0x%llx puerta 0x%llx\\n"': '"host installed by data: pid %d base 0x%llx gate 0x%llx\\n"', '"filtro del mando: %s\\n"': '"controller filter: %s\\n"', '"fallo"': '"fail"', '"host instalado: pid %d base 0x%llx destino 0x%llx dibujo %s\\n"': '"host installed: pid %d base 0x%llx target 0x%llx draw %s\\n"', '"el juego empieza en 0x%llx%s\\n"': '"game starts at 0x%llx%s\\n"', '"version del juego: %s\\n"': '"game version: %s\\n"', '"%s: entro solo por los datos. El juego empieza en 0x%llx\\n"': '"%s: entering through data only. Game starts at 0x%llx\\n"', '"no reconozco este juego: no lo toco. Conozco:"': '"unknown game: not touching it. Known:"', '"las ultimas %d veces el juego no llego a durar\\n"': '"the game did not last the last %d times\\n"', '"consola: firmware %08x, cargador "': '"console: firmware %08x, loader "', '"ya hay otro cargador vivo: salgo\\n"': '"another loader is already running: exiting\\n"', '"sin juego\\n"': '"no game\\n"', '"juego nuevo, pid %d\\n"': '"new game, pid %d\\n"', '"las casillas de los guiones siguen ocupadas"': '"script slots are still taken"', '"no reconozco este juego"': '"unknown game"', '"mods: %s se queda fuera\\n"': '"mods: %s left out\\n"', '"mods: %s es del PC, aqui sobra: no se carga\\n"': '"mods: %s is PC only, not needed here: not loaded\\n"', '"mods: %s hay que descomprimirlo\\n"': '"mods: %s must be unzipped\\n"', '"mods: %s no es un mod de Windows de 64 bits\\n"': '"mods: %s is not a 64-bit Windows mod\\n"', '"mods: sin memoria para el indice de %u ficheros\\n"': '"mods: no memory for the index of %u files\\n"', '"mods: %s: no se puede usar en la PS5\\n"': '"mods: %s: cannot be used on PS5\\n"', '"mods: %s: el juego no lo puede leer de ahi\\n"': '"mods: %s: the game cannot read it from there\\n"', '"mods: con las peticiones de "': '"mods: with the requests from "', '"mods: %s no se puede leer: se queda fuera\\n"': '"mods: %s cannot be read: left out\\n"', '"mods: imagen sin nada que ver o rota: %s\\n"': '"mods: image empty or broken: %s\\n"'}

lit = re.compile(r'"(?:[^"\\\n]|\\.)*"')

def edit(path, pairs):
    s = open(path, encoding="utf-8").read()
    for a, b in pairs:
        if a not in s:
            print("WARNING: not found in", path, ":", a[:60])
        s = s.replace(a, b)
    open(path, "w", encoding="utf-8").write(s)

# English logs
for f in ("payload/loader.c", "payload/modfolder.h"):
    s = open(f, encoding="utf-8").read()
    s = lit.sub(lambda m: LOGS.get(m[0], m[0]), s)
    open(f, "w", encoding="utf-8").write(s)

# Red and black look, header, credit
edit("payload/screen/page.html", [
    ('<p class="brand">VIModLoader</p>',
     '<p class="brand">7osloader port</p><p class="about">Based on VIModLoader by flashierpeak &middot; GPL-3.0</p>'),
    ('</style>',
     '.brand{top:1.8rem;font-size:3.4rem;width:90rem;padding-bottom:.6rem;border-bottom:.6rem solid #d00000}\n'
     '.stage>.about{top:54rem;font-size:1.3rem;color:var(--quiet)}\n</style>'),
])
s = open("payload/screen/page.html", encoding="utf-8").read()
for a, b in {"#fff3df": "#f5f5f5", "#1b0f45": "#000000", "#2a1254": "#120000", "#4d1a62": "#2a0000",
             "#74226a": "#4a0000", "#ff4f86": "#d00000", "#ffc46b": "#ff5a4a", "#7df5dc": "#ff2a2a",
             "#a9fae9": "#ff6a6a", "rgba(255, 79, 134, 0": "rgba(208, 0, 0, 0",
             "rgba(255, 196, 107, 0": "rgba(255, 90, 74, 0"}.items():
    s = s.replace(a, b)
open("payload/screen/page.html", "w", encoding="utf-8").write(s)

# Folder and name. Lines with the author's credit are left alone.
for root, _, files in os.walk("."):
    for f in files:
        if not f.endswith((".c", ".h", ".cpp", ".html")) or root.startswith(("./ref", "./mods", "./.git")):
            continue
        p = os.path.join(root, f)
        try:
            s = open(p, encoding="utf-8").read()
        except UnicodeDecodeError:
            continue
        o = s
        s = s.replace("GTAVI-MODS", "7osloader").replace("VIModLoader.log", "7osLoader.log")
        out = []
        for line in s.split("\n"):
            if "flashierpeak" not in line and "Copyright" not in line:
                if f.endswith(".html"):
                    line = line.replace("VIModLoader", "7os Loader")
                elif not line.lstrip().startswith("#include"):
                    line = lit.sub(lambda m: m[0].replace("VIModLoader", "7os Loader"), line)
            out.append(line)
        s = "\n".join(out)
        if s != o:
            open(p, "w", encoding="utf-8").write(s)
            print("changed", p)

# USB copy (progress, space check, off switch) and safe mode
USBSYNC = r"""/* Added by 7os Loader: keep a console copy of the USB mods, and safe mode. */
#include <dirent.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/vfs.h>
#else
#include <sys/param.h>
#include <sys/mount.h>
#endif

#define SYNC_SPARE (1024ull * 1024 * 1024)

struct SyncJob {
    int copy;              /* 0: only count */
    int files, done;
    uint64_t bytes;
    void (*progress)(int done, int files);
    time_t told;
};

/* Compare bytes when metadata differs: USB clocks and copied timestamps are not reliable. */
static int sync_same_file(const char* from, const char* to, off_t size) {
    int a = open(from, O_RDONLY), b = open(to, O_RDONLY);
    if (a < 0 || b < 0) { if (a >= 0) close(a); if (b >= 0) close(b); return 0; }
    static unsigned char left[65536], right[65536];
    off_t left_bytes = size;
    int same = 1;
    while (left_bytes > 0) {
        size_t want = left_bytes > (off_t)sizeof left ? sizeof left : (size_t)left_bytes;
        ssize_t na = read(a, left, want), nb = read(b, right, want);
        if (na != (ssize_t)want || nb != (ssize_t)want || memcmp(left, right, want)) { same = 0; break; }
        left_bytes -= (off_t)want;
    }
    close(a); close(b);
    return same;
}
static int sync_file(const char* from, const char* to, const struct stat* src, struct SyncJob* job) {
    struct stat dst;
    if (!stat(to, &dst) && S_ISREG(dst.st_mode) && dst.st_size == src->st_size &&
        sync_same_file(from, to, src->st_size)) return 0;
    if (!job->copy) { job->files++; job->bytes += (uint64_t)src->st_size; return 0; }
    char part[1100];
    snprintf(part, sizeof part, "%s.part", to);
    int in = open(from, O_RDONLY);
    if (in < 0) return -1;
    int out = open(part, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (out < 0) { close(in); return -1; }
    static char buf[1 << 20];
    ssize_t n;
    int bad = 0;
    while (!bad && (n = read(in, buf, sizeof buf)) > 0) {
        for (ssize_t at = 0, w; at < n; at += w)
            if ((w = write(out, buf + at, (size_t)(n - at))) <= 0) { bad = 1; break; }
        if (job->progress && time(NULL) - job->told >= 10) job->told = time(NULL), job->progress(job->done, job->files);
    }
    if (n < 0) bad = 1;
    close(in);
    if (close(out)) bad = 1;
    if (bad || rename(part, to)) { unlink(part); return -1; }
    job->done++;
    return 0;
}

static void sync_remove_tree(const char* path) {
    struct stat st;
    if (lstat(path, &st)) return;
    if (S_ISDIR(st.st_mode)) {
        DIR* d = opendir(path);
        if (d) {
            struct dirent* e;
            while ((e = readdir(d))) {
                if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
                char child[1024];
                if (snprintf(child, sizeof child, "%s/%s", path, e->d_name) < (int)sizeof child)
                    sync_remove_tree(child);
            }
            closedir(d);
        }
        rmdir(path);
    } else unlink(path);
}
/* Prune only inside a mod folder that exists on USB. Other internal mods are untouched. */
static void sync_prune_mod(const char* from, const char* to) {
    DIR* d = opendir(to);
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char src[1024], dst[1024];
        struct stat a, b;
        if (snprintf(src, sizeof src, "%s/%s", from, e->d_name) >= (int)sizeof src ||
            snprintf(dst, sizeof dst, "%s/%s", to, e->d_name) >= (int)sizeof dst) continue;
        if (lstat(dst, &b)) continue;
        if (lstat(src, &a) || S_ISDIR(a.st_mode) != S_ISDIR(b.st_mode)) sync_remove_tree(dst);
        else if (S_ISDIR(a.st_mode)) sync_prune_mod(src, dst);
    }
    closedir(d);
}

/* off: where turned-off mods live; only checked at the top level */
static int sync_folder(const char* from, const char* to, const char* off, struct SyncJob* job) {
    DIR* d = opendir(from);
    if (!d) return -1;
    int bad = 0;
    struct dirent* e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || (off && !strcasecmp(e->d_name, "no-copy.txt"))) continue;
        char a[1024], b[1024], o[1024];
        struct stat st, gone;
        if (snprintf(a, sizeof a, "%s/%s", from, e->d_name) >= (int)sizeof a ||
            snprintf(b, sizeof b, "%s/%s", to, e->d_name) >= (int)sizeof b) { bad = -1; continue; }
        if (off) {
            snprintf(o, sizeof o, "%s/%s", off, e->d_name);
            if (!stat(o, &gone)) continue;
        }
        if (stat(a, &st)) { bad = -1; continue; }
        if (S_ISDIR(st.st_mode)) { if (sync_folder(a, b, NULL, job)) bad = -1; else if (off && job->copy) sync_prune_mod(a, b); }
        else if (S_ISREG(st.st_mode)) {
            if (job->copy && sync_mkdirs(to)) bad = -1;
            else if (sync_file(a, b, &st, job)) bad = -1;
        }
    }
    closedir(d);
    return bad;
}

/* Create only the parent directories needed by a real file copy.
   This avoids leaving empty USB directory trees in internal storage. */
static int sync_mkdirs(const char* path) {
    char tmp[1024];
    size_t n = strlen(path);
    if (!n || n >= sizeof tmp) return -1;
    memcpy(tmp, path, n + 1);
    for (char* p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(tmp, 0777) && errno != EEXIST) return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0777) && errno != EEXIST) return -1;
    struct stat st;
    return stat(tmp, &st) || !S_ISDIR(st.st_mode) ? -1 : 0;
}

static int sync_fits(const char* where, uint64_t need) {
    struct statfs s;
    if (statfs(where, &s)) return 1; /* unknown: let the copy try */
    return (uint64_t)s.f_bavail * (uint64_t)s.f_bsize >= need + SYNC_SPARE;
}

/* Safe mode: move the newest mod (file and its folder) to the turned-off folder */
static int turn_off_newest(const char* mods, const char* off, char* name, size_t size) {
    DIR* d = opendir(mods);
    if (!d) return 0;
    struct dirent* e;
    time_t newest = 0;
    char best[256] = "";
    while ((e = readdir(d))) {
        char p[1024];
        struct stat st;
        const char* dot = strrchr(e->d_name, '.');
        if (e->d_name[0] == '.') continue;
        snprintf(p, sizeof p, "%s/%s", mods, e->d_name);
        if (stat(p, &st)) continue;
        if (!S_ISDIR(st.st_mode) && !(dot && (!strcasecmp(dot, ".asi") || !strcasecmp(dot, ".dll")))) continue;
        if (st.st_mtime >= newest) newest = st.st_mtime, snprintf(best, sizeof best, "%s", e->d_name);
    }
    if (!best[0]) { closedir(d); return 0; }
    char stem[256];
    snprintf(stem, sizeof stem, "%s", best);
    char* cut = strrchr(stem, '.');
    if (cut && (!strcasecmp(cut, ".asi") || !strcasecmp(cut, ".dll"))) *cut = 0;
    mkdir(off, 0777);
    const size_t len = strlen(stem);
    int moved = 0;
    rewinddir(d);
    while ((e = readdir(d))) {
        const char* rest = e->d_name + len;
        if (strncasecmp(e->d_name, stem, len) || (*rest && strcasecmp(rest, ".asi") && strcasecmp(rest, ".dll"))) continue;
        char a[1024], b[1024];
        snprintf(a, sizeof a, "%s/%s", mods, e->d_name);
        snprintf(b, sizeof b, "%s/%s", off, e->d_name);
        if (!rename(a, b)) moved++;
    }
    closedir(d);
    snprintf(name, size, "%s", stem);
    return moved;
}
"""
open("payload/usbsync.h", "w").write(USBSYNC)

CALL = r"""static void sync_progress(int done, int files) {
    notice("7os Loader: copying from USB, %d of %d files.", done, files);
}
static void sync_usb(void) {
    static time_t last_check;
    const time_t now = time(NULL);
    if (page_busy() || (last_check && now - last_check < 5)) return;
    last_check = now;
    for (int i = 0; i < USB_DRIVES; i++) {
        char from[64], flag[96];
        struct stat st;
        snprintf(from, sizeof from, "/mnt/usb%d/" MODS_FOLDER "/mods", i);
        if (stat(from, &st) || !S_ISDIR(st.st_mode)) continue;
        snprintf(flag, sizeof flag, "%s/no-copy.txt", from);
        if (!stat(flag, &st)) continue; /* read straight from USB */
        struct SyncJob job;
        memset(&job, 0, sizeof job);
        int bad = sync_folder(from, MODS_HOME "/mods", "/data/" MODS_FOLDER "-apagados", &job);
        if (bad) { notice("7os Loader: USB scan failed. Check the USB and loader log."); continue; }
        if (!job.files) { g_usb_copied[i] = 1; continue; }
        notice("7os Loader: checking USB mods: %d changed file(s).", job.files);
        if (!sync_fits(MODS_HOME, job.bytes)) {
            notice("7os Loader: not enough space to copy (%d MB needed). Reading from USB.", (int)((job.bytes + SYNC_SPARE) >> 20));
            continue;
        }
        job.copy = 1, job.progress = sync_progress, job.told = time(NULL);
        notice("7os Loader: copying %d changed file(s) from USB.", job.files);
        bad = sync_folder(from, MODS_HOME "/mods", "/data/" MODS_FOLDER "-apagados", &job);
        if (bad) { notice("7os Loader: USB copy failed. Check the loader log."); continue; }
        g_usb_copied[i] = 1;
        notice("7os Loader: USB sync complete: %d file(s) updated.", job.done);
    }
}
"""

SAFE = r"""        if (n >= 3) {
            char name[256];
            if (turn_off_newest(MODS_HOME, MODS_OFF, name, sizeof name)) {
                notice("7os Loader: safe mode turned off %s.\nClose the game and open it again.", name);
                n = 0;
            }
        }
"""
s = open("payload/loader.c", encoding="utf-8").read()
def swap(a, b):
    global s
    if s.count(a) != 1:
        raise SystemExit("customize.py: cannot add new features, not found: " + a)
    s = s.replace(a, b)
# USB is catalogue-only: the Media app reads mods in place.
# Installation/copying happens only after an explicit Install/Replace action.
swap('    starts_write(g_starts = n + 1);\n', SAFE + '    starts_write(g_starts = n + 1);\n')
open("payload/loader.c", "w", encoding="utf-8").write(s)

# Show only mods in the list: hide leftover folders
p = "payload/screen/page.html"
edit(p, [
    ("var on = mods.mods.filter(function (m) { return m.on && m.kind !== 'zip'; })",
     "var on = mods.mods.filter(isMod).filter(function (m) { return m.on && m.kind !== 'zip'; })"),
    ("function render() {\n",
     "function isMod(m) { return m.why !== 'nothing' && !/^(asi|dll|logs)$/i.test(nameOf(m)); }\nfunction render() {\n"),
    (".stage>.about{top:54rem;", ".list{height:33.6rem}\n.stage>.about{top:54.4rem;"),
])
# Safe mode must never pick those folders
edit("payload/usbsync.h", [("if (e->d_name[0] == '.') continue;\n        snprintf(p,",
     "if (e->d_name[0] == '.' || !strcasecmp(e->d_name, \"logs\") || !strcasecmp(e->d_name, \"asi\") || !strcasecmp(e->d_name, \"dll\")) continue;\n        snprintf(p,")])

# Normal system font instead of the blocky one; hide the car pack's helper zip
edit("payload/screen/page.html", [
    ('h1, b, .percent, button { font-family: "Rotulo", ', 'h1, b, .percent, button { font-family: '),
    ("function isMod(m) { return ", "function isMod(m) { return !/^pack-extras\\.zip$/i.test(nameOf(m)) && "),
])

# Make the USB folder by itself and put loose mods in it
ARRANGE = r"""
static int sync_is_mod(const char* name) {
    const char* dot = strrchr(name, '.');
    return dot && (!strcasecmp(dot, ".asi") || !strcasecmp(dot, ".dll"));
}
/* Move every .asi / .dll in from, with its folder of the same name, into to. Never overwrites. */
static void gather_mods(const char* from, const char* to) {
    for (int again = 1, turns = 0; again && turns < 200; turns++) {
        again = 0;
        DIR* d = opendir(from);
        if (!d) return;
        struct dirent* e;
        while ((e = readdir(d))) {
            if (e->d_name[0] == '.' || !sync_is_mod(e->d_name)) continue;
            char a[1024], b[1024], stem[256];
            struct stat st;
            snprintf(a, sizeof a, "%s/%s", from, e->d_name);
            snprintf(b, sizeof b, "%s/%s", to, e->d_name);
            if (!stat(b, &st) || rename(a, b)) continue;
            snprintf(stem, sizeof stem, "%s", e->d_name);
            *strrchr(stem, '.') = 0;
            snprintf(a, sizeof a, "%s/%s", from, stem);
            snprintf(b, sizeof b, "%s/%s", to, stem);
            if (!stat(a, &st) && S_ISDIR(st.st_mode) && stat(b, &st)) rename(a, b);
            again = 1;
            break;
        }
        closedir(d);
    }
}
/* drive: the top of a USB drive; name: the mods folder on it */
static void arrange_drive(const char* drive, const char* name) {
    char mods[256], sub[300];
    struct stat st, above;
    DIR* d = opendir(drive);
    if (!d) return;
    int any = 0;
    struct dirent* e;
    while ((e = readdir(d)))
        if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) any = 1;
    closedir(d);
    snprintf(sub, sizeof sub, "%s/..", drive);
    if (!any && !(!stat(drive, &st) && !stat(sub, &above) && st.st_dev != above.st_dev)) return;
    snprintf(mods, sizeof mods, "%s/%s", drive, name);
    mkdir(mods, 0777);
    gather_mods(drive, mods);
    snprintf(sub, sizeof sub, "%s/asi", drive), gather_mods(sub, mods);
    snprintf(sub, sizeof sub, "%s/dll", drive), gather_mods(sub, mods);
    snprintf(sub, sizeof sub, "%s/asi", mods), gather_mods(sub, mods);
    snprintf(sub, sizeof sub, "%s/dll", mods), gather_mods(sub, mods);
}
"""
with open("payload/usbsync.h", "a") as f:
    f.write(ARRANGE)
edit("payload/loader.c", [
    ('        snprintf(from, sizeof from, "/mnt/usb%d/" MODS_FOLDER, i);\n        if (stat(from, &st)',
     '        snprintf(from, sizeof from, "/mnt/usb%d", i);\n        arrange_drive(from, MODS_FOLDER);\n'
     '        snprintf(from, sizeof from, "/mnt/usb%d/" MODS_FOLDER, i);\n        if (stat(from, &st)'),
    ('static void sync_usb(void) {\n', 'static void sync_usb(void) {\n    gather_mods(MODS_HOME "/asi", MODS_HOME);\n    gather_mods(MODS_HOME "/dll", MODS_HOME);\n'),
])

PATH = "payload/manage/manage.cpp"

DIAGNOSTICS = r"""std::string diagnostic_tail() {
    const char* const paths[] = {"/data/7osloader-report.txt", "/data/7osloader/7OSML.log"};
    for (const char* path : paths) {
        FILE* f = fopen(path, "r");
        if (!f) continue;
        if (fseek(f, 0, SEEK_END)) { fclose(f); continue; }
        const long size = ftell(f);
        const long from = size > (64 << 10) ? size - (64 << 10) : 0;
        if (fseek(f, from, SEEK_SET)) { fclose(f); continue; }
        char line[512];
        if (from) (void)fgets(line, sizeof line, f);
        std::vector<std::string> found;
        while (fgets(line, sizeof line, f)) {
            if (!strstr(line, "[pe][error]") && !strstr(line, "[diagnostic]") &&
                !strstr(line, "NEEDS ") && !strstr(line, "MISSING") &&
                !strstr(line, "no tiene") && !strstr(line, "FALTA")) continue;
            line[strcspn(line, "\r\n")] = 0;
            found.emplace_back(line);
            if (found.size() > 24) found.erase(found.begin());
        }
        fclose(f);
        if (!found.empty()) {
            std::string out;
            for (const std::string& item : found) out += (out.empty() ? "" : "\n") + item;
            return out;
        }
    }
    return "No runtime error events recorded in the latest report.";
}

""" 

TIDY = r"""std::string tidy_name(std::string name) {
    bool start = true;
    for (char& c : name) {
        if (c == '_' || c == '-') c = ' ';
        else if (start && c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        start = c == ' ';
    }
    return name;
}

"""

s = open(PATH, encoding="utf-8").read()

def swap(a, b):
    global s
    if s.count(a) != 1:
        raise SystemExit("customize_usb.py: not found: " + a)
    s = s.replace(a, b)

swap("void publish() {\n", ("" if "std::string diagnostic_tail()" in s else DIAGNOSTICS) + "std::string tidy_name(std::string name);\n\nvoid publish() {\n")
if "tidy_name(r.unit.name)" not in s:
    anchor = "    const uint64_t free = room();\\n"
    at = s.find(anchor)
    if at < 0:
        raise SystemExit("customize_usb.py: publish room anchor not found")
    tidy = ("    for (Row& r : mods) if (r.unit.kind == Kind::Code) r.unit.name = tidy_name(r.unit.name);\\n"
            "    for (Row& r : usb) if (r.unit.kind == Kind::Code) r.unit.name = tidy_name(r.unit.name);\\n")
    s = s[:at] + tidy + s[at:]
swap("void run() {\n", TIDY + "void run() {\n")
open(PATH, "w", encoding="utf-8").write(s)
print("USB catalogue-only mode ready; manual install required")

# Faster repeat starts: a USB file dated ahead of the console clock was copied again every time
PATH = "payload/usbsync.h"
s = open(PATH, encoding="utf-8").read()
swap("#include <time.h>\n", "#include <time.h>\n#include <sys/time.h>\n")
swap("    if (bad || rename(part, to)) { unlink(part); return -1; }\n",
     "    if (bad || rename(part, to)) { unlink(part); return -1; }\n"
     "    if (src->st_mtime > time(NULL)) {\n"
     "        const struct timeval when[2] = {{src->st_mtime, 0}, {src->st_mtime, 0}};\n"
     "        utimes(to, when);\n"
     "    }\n")
open(PATH, "w", encoding="utf-8").write(s)
print("USB date fix ready")

# Approval for new mods, and a backup of what mods have saved
SAFETY = r"""
/* A new mod is moved to "turned off" until it is turned on in the menu. The first run approves what is there. */
static int ok_listed(const char* list, const char* name) {
    FILE* f = fopen(list, "r");
    if (!f) return 0;
    char line[300];
    int found = 0;
    while (!found && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        found = !strcasecmp(line, name);
    }
    fclose(f);
    return found;
}
static int ok_is_code(const char* path, const char* name, int depth) {
    struct stat st;
    if (stat(path, &st)) return 0;
    if (!S_ISDIR(st.st_mode)) return sync_is_mod(name);
    if (depth > 2) return 0;
    DIR* d = opendir(path);
    if (!d) return 0;
    struct dirent* e;
    int found = 0;
    while (!found && (e = readdir(d))) {
        char sub[1024];
        if (e->d_name[0] == '.') continue;
        snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
        found = ok_is_code(sub, e->d_name, depth + 1);
    }
    closedir(d);
    return found;
}
static int approve_gate(const char* mods, const char* off, const char* list) {
    struct stat st;
    const int first = stat(list, &st) != 0;
    int held = 0;
    for (int turns = 0; turns < 300; turns++) {
        DIR* d = opendir(mods);
        if (!d) return held;
        struct dirent* e;
        char name[256] = "", a[1024], b[1024];
        while ((e = readdir(d))) {
            if (e->d_name[0] == '.' || ok_listed(list, e->d_name)) continue;
            snprintf(a, sizeof a, "%s/%s", mods, e->d_name);
            if (!ok_is_code(a, e->d_name, 0)) continue;
            snprintf(name, sizeof name, "%s", e->d_name);
            break;
        }
        closedir(d);
        if (!name[0]) break;
        FILE* f = fopen(list, "a");
        if (!f) return held;
        fprintf(f, "%s\n", name);
        fclose(f);
        if (first) continue;
        snprintf(a, sizeof a, "%s/%s", mods, name);
        snprintf(b, sizeof b, "%s/%s", off, name);
        mkdir(off, 0777);
        if (!stat(b, &st) || rename(a, b)) continue;
        held++;
        char* dot = strrchr(a, '.');
        char* dot2 = strrchr(b, '.');
        if (sync_is_mod(name) && dot && dot2) {
            *dot = 0, *dot2 = 0; /* its folder of the same name */
            if (!stat(a, &st) && S_ISDIR(st.st_mode) && stat(b, &st)) rename(a, b);
        }
    }
    if (first) { FILE* f = fopen(list, "a"); if (f) fclose(f); }
    return held;
}
static void drop_old(const char* path) {
    DIR* d = opendir(path);
    if (!d) { unlink(path); return; }
    struct dirent* e;
    while ((e = readdir(d))) {
        char sub[1024];
        struct stat st;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
        if (!lstat(sub, &st) && S_ISDIR(st.st_mode)) drop_old(sub);
        else unlink(sub);
    }
    closedir(d);
    rmdir(path);
}
/* Keeps the last three copies of the files mods have saved. Not the game's own saves. */
static int backup_saves(const char* saves, const char* root) {
    struct stat st;
    if (stat(saves, &st) || !S_ISDIR(st.st_mode)) return 0;
    mkdir(root, 0777);
    char a[512], b[512];
    snprintf(a, sizeof a, "%s/saves-3", root);
    drop_old(a); /* only the oldest of the three copies */
    snprintf(b, sizeof b, "%s/saves-2", root);
    rename(b, a);
    snprintf(a, sizeof a, "%s/saves-1", root);
    rename(a, b);
    struct SyncJob job;
    memset(&job, 0, sizeof job);
    job.copy = 1;
    return !sync_folder(saves, a, NULL, &job);
}
"""
with open("payload/usbsync.h", "a", encoding="utf-8") as f:
    f.write(SAFETY)
PATH = "payload/loader.c"
s = open(PATH, encoding="utf-8").read()
swap("    int n = 0;\n    out[n++] = MODS_HOME;\n",
     "    int n = 0;\n"
     "    if (approve_gate(MODS_HOME, \"/data/\" MODS_FOLDER \"-apagados\", \"/data/7osloader-approved.txt\"))\n"
     "        notice(\"7OSML: new mod turned off. Turn it on in the menu to approve it.\");\n"
     "    out[n++] = MODS_HOME;\n")
# USB discovery no longer copies files; no sync_usb hook is installed here.
open(PATH, "w", encoding="utf-8").write(s)
print("Approval and backup ready")

# Timings and imported DLLs in the log, and safe mode that goes back to the last working setup
SMART = r"""
/* The mods that were on during the last session that lasted. */
static void save_good(const char* mods, const char* list) {
    DIR* d = opendir(mods);
    if (!d) return;
    FILE* f = fopen(list, "w");
    struct dirent* e;
    while (f && (e = readdir(d)))
        if (e->d_name[0] != '.') fprintf(f, "%s\n", e->d_name);
    if (f) fclose(f);
    closedir(d);
}
/* Turns off the mods added since then. Never turns anything on. Returns how many. */
static int undo_new(const char* mods, const char* off, const char* list) {
    struct stat st;
    if (stat(list, &st)) return 0;
    int moved = 0;
    for (int turns = 0; turns < 300; turns++) {
        DIR* d = opendir(mods);
        if (!d) break;
        struct dirent* e;
        char a[1024], b[1024];
        int found = 0;
        while (!found && (e = readdir(d))) {
            if (e->d_name[0] == '.' || ok_listed(list, e->d_name)) continue;
            snprintf(a, sizeof a, "%s/%s", mods, e->d_name);
            snprintf(b, sizeof b, "%s/%s", off, e->d_name);
            if (!ok_is_code(a, e->d_name, 0) || !stat(b, &st)) continue;
            mkdir(off, 0777);
            found = !rename(a, b);
        }
        closedir(d);
        if (!found) break;
        moved++;
    }
    return moved;
}
/* Writes to the log which DLLs each loose 64-bit mod asks Windows for. Information only. */
static uint32_t sync_pe_u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static long sync_pe_at(const uint8_t* sec, int n, uint32_t rva) {
    for (int i = 0; i < n; i++, sec += 40) {
        const uint32_t va = sync_pe_u32(sec + 12), size = sync_pe_u32(sec + 16), raw = sync_pe_u32(sec + 20);
        if (rva >= va && rva - va < size) return (long)(raw + (rva - va));
    }
    return -1;
}
static void log_imports(const char* path, const char* mod) {
    FILE* f = fopen(path, "rb");
    if (!f) return;
    uint8_t h[4096], opt[240], sec[96 * 40], row[32];
    if (fread(h, 1, 64, f) != 64 || h[0] != 'M' || h[1] != 'Z') goto end;
    const long pe = (long)sync_pe_u32(h + 60);
    if (fseek(f, pe, SEEK_SET) || fread(h, 1, 24, f) != 24 || memcmp(h, "PE\0\0", 4)) goto end;
    const int n = h[6] | h[7] << 8, optsize = h[20] | h[21] << 8;
    if (n > 96 || optsize < 240 || fread(opt, 1, 240, f) != 240 || (opt[0] | opt[1] << 8) != 0x20b) goto end;
    if (fseek(f, pe + 24 + optsize, SEEK_SET) || fread(sec, 40, (size_t)n, f) != (size_t)n) goto end;
    for (int kind = 0; kind < 2; kind++) { /* imports, then delay-loaded imports */
        const uint32_t dir = sync_pe_u32(opt + 112 + 8 * (kind ? 13 : 1));
        const int size = kind ? 32 : 20, name_at = kind ? 4 : 12;
        long at = dir ? sync_pe_at(sec, n, dir) : -1;
        for (int i = 0; at >= 0 && i < 100; i++) {
            if (fseek(f, at + (long)i * size, SEEK_SET) || fread(row, 1, (size_t)size, f) != (size_t)size) break;
            const uint32_t rva = sync_pe_u32(row + name_at);
            const long where = rva ? sync_pe_at(sec, n, rva) : -1;
            char name[64] = "";
            if (where < 0 || fseek(f, where, SEEK_SET) || !fread(name, 1, sizeof name - 1, f)) break;
            printf("mods: %s asks for %s%s\n", mod, name, kind ? " (when needed)" : "");
        }
    }
end:
    fclose(f);
}
static void log_all_imports(const char* mods) {
    DIR* d = opendir(mods);
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d))) {
        char p[1024];
        if (e->d_name[0] == '.' || !sync_is_mod(e->d_name)) continue;
        snprintf(p, sizeof p, "%s/%s", mods, e->d_name);
        log_imports(p, e->d_name);
    }
    closedir(d);
}
"""
with open("payload/usbsync.h", "a", encoding="utf-8") as f:
    f.write(SMART)
PATH = "payload/loader.c"
s = open(PATH, encoding="utf-8").read()
swap("static void starts_good(void) { if (g_starts > 0) starts_write(g_starts = 0); }\n",
     "static void starts_good(void) {\n"
     "    if (g_starts > 0) starts_write(g_starts = 0), save_good(MODS_HOME, \"/data/7osloader-lastgood.txt\");\n"
     "}\n")
swap("        if (n >= 3) {\n            char name[256];\n",
     "        if (n >= 3 && undo_new(MODS_HOME, \"/data/\" MODS_FOLDER \"-apagados\", \"/data/7osloader-lastgood.txt\")) {\n"
     "            notice(\"7OSML: back to your last working setup.\\nClose the game and open it again.\");\n"
     "            n = 0;\n"
     "        }\n"
     "        if (n >= 3) {\n            char name[256];\n")
# Import inventory is emitted by the normal mod scan/log path.
swap("    mods_gather(&s, roots, count);\n",
     "    const long long read_from = (long long)now_ms();\n"
     "    mods_gather(&s, roots, count);\n"
     "    printf(\"time: reading the mods %lld ms\\n\", (long long)now_ms() - read_from);\n")
open(PATH, "w", encoding="utf-8").write(s)
print("Timings, import log and last working setup ready")

# Searchable mod library and diagnostics screens (was customize_library.py)
PAGE = "payload/screen/page.html"
html = open(PAGE, encoding="utf-8").read()

def replace_once(source, old, new, label):
    count = source.count(old)
    if count != 1:
        raise SystemExit(f"customize.py: expected one match for {label}, found {count}")
    return source.replace(old, new, 1)

html = replace_once(html, '<section class="view ask">', """
  <section class="view library">
    <h1>Mod Library</h1>
    <button class="corner" id="libraryBack">Back</button>
    <input id="librarySearch" type="search" placeholder="Search mods">
    <div class="list" id="libraryList"></div>
    <p class="empty" id="libraryEmpty"></p>
  </section>
  <section class="view diagnostics">
    <h1>Diagnostics</h1>
    <button class="corner" id="diagBack">Back</button>
    <div class="list" id="diagnosticsList"></div>
  </section>
  <section class="view ask">""", "new screens")

html = replace_once(html, "</style>", """
[data-view="library"] .library,
[data-view="diagnostics"] .diagnostics {
  opacity: 1;
  visibility: visible;
}
[data-view="library"] .track,
[data-view="diagnostics"] .track {
  visibility: hidden;
}
.library input {
  position: absolute;
  left: var(--margin);
  top: 14.8rem;
  width: 55rem;
  height: 3.8rem;
  padding: 0 1rem;
  border: .15rem solid #a9001b;
  border-radius: .6rem;
  background: #111;
  color: #fff;
  font-size: 1.8rem;
}
.library .list,
.diagnostics .list {
  top: 19.1rem;
}
</style>""", "style closing tag")

html = replace_once(html, "function render() {", r"""
function renderLibrary() {
  var list = $('libraryList');
  var emptyBox = $('libraryEmpty');
  if (!list || !mods) return;
  list.textContent = '';
  var query = $('librarySearch').value.toLowerCase().trim();
  var items = mods.mods.filter(isMod).filter(function (m) {
    return !query || nameOf(m).toLowerCase().indexOf(query) !== -1;
  });
  if (!items.length) {
    empty('libraryEmpty', ['No matching mods', 'Try another search.']);
    return;
  }
  empty('libraryEmpty', null);
  sorted(items).forEach(function (m) {
    var row = document.createElement('div');
    row.className = 'row' + (m.why && m.why !== 'nothing' ? ' warn' : '');
    var info = document.createElement('div');
    var title = document.createElement('b');
    var detail = document.createElement('span');
    title.textContent = nameOf(m);
    detail.textContent =
      (T.kinds[m.kind] || 'Other') + ' \u00b7 ' +
      (m.on ? 'Enabled' : 'Disabled') +
      (m.version ? ' \u00b7 v' + m.version : '');
    info.appendChild(title);
    info.appendChild(detail);
    row.appendChild(info);
    list.appendChild(row);
  });
}
function renderDiagnostics() {
  var list = $('diagnosticsList');
  if (!list || !mods) return;
  list.textContent = '';
  function add(titleText, detailText, warning) {
    var row = document.createElement('div');
    row.className = 'row' + (warning ? ' warn' : '');
    var info = document.createElement('div');
    var title = document.createElement('b');
    var detail = document.createElement('span');
    title.textContent = titleText;
    detail.textContent = detailText;
    info.appendChild(title);
    info.appendChild(detail);
    row.appendChild(info);
    list.appendChild(row);
  }
  var warnings = mods.mods.filter(function (m) {
    return m.why && m.why !== 'nothing';
  });
  add('Catalog scan', warnings.length
    ? warnings.length + ' item(s) need attention.'
    : 'No catalog warnings reported.', !!warnings.length);
  var codes = {
    needs: '7OS-DLL-001', bits: '7OS-PE-001',
    zip: '7OS-ARCHIVE-001', archive: '7OS-ARCHIVE-002',
    zip_inside: '7OS-ARCHIVE-003', parts: '7OS-MODEL-001',
    inside: '7OS-FOLDER-001', nothing: '7OS-MOD-001',
    lost: '7OS-FILE-001', many_files: '7OS-LIMIT-001',
    room: '7OS-STORAGE-001', write: '7OS-STORAGE-002'
  };
  warnings.forEach(function (m) {
    var detail = because(m.why, m.what);
    if (m.folder) detail += ' | Folder: ' + clean(m.folder);
    if (m.files && m.files.length) detail += ' | Files: ' + m.files.map(clean).join(', ');
    if (m.version) detail += ' | Version: ' + clean(m.version);
    if (m.why === 'needs') detail += ' | Imported DLL dependency was not found in the loader built-ins or scanned mod set.';
    if (m.why === 'bits') detail += ' | PE machine type is not x86-64.';
    add((codes[m.why] || '7OS-CHECK-001') + ' · ' + nameOf(m), detail, true);
  });
  if (mods.op) {
    add(
      'Latest operation',
      String(mods.op.verb || 'Unknown') + ' \u00b7 ' +
      String(mods.op.name || '') + ' \u00b7 ' +
      String(mods.op.stage || 'Unknown') +
      (mods.op.why ? ' \u00b7 ' + String(mods.op.what || mods.op.why) : ''),
      mods.op.stage === 'failed'
    );
  }
  var dependencies = mods.mods.filter(function (m) {
    return m.version && m.version.indexOf('Needs:') !== -1;
  });
  dependencies.forEach(function (m) {
    add('7OS-DLL-002 · ' + nameOf(m), m.version + (m.folder ? ' | Folder: ' + clean(m.folder) : ''), true);
  });
  var runtime = String(mods.diagnostics || '').split(/\r?\n/).filter(Boolean);
  var hasRuntime = runtime.length && runtime[0] !== 'No runtime error events recorded in the latest report.';
  add('Runtime diagnostics', hasRuntime ? runtime.length + ' recent event(s). Details and codes follow.' : 'No runtime error events recorded in the latest report.', !!hasRuntime);
  if (hasRuntime) runtime.forEach(function (line) {
    var code = '7OS-RUNTIME-001';
    var subject = 'Runtime';
    var value;
    if (line.indexOf('NEEDS ') !== -1) code = '7OS-DLL-002';
    else if ((value = line.match(/\bcode=([A-Za-z0-9_-]+)/))) code = value[1];
    else if ((value = line.match(/\bstatus=([0-9]+)/))) {
      var peCodes = { '1': '7OS-PE-002', '2': '7OS-PE-001', '3': '7OS-PE-003', '4': '7OS-PE-004', '5': '7OS-PE-005', '6': '7OS-PE-006', '7': '7OS-PE-007' };
      code = peCodes[value[1]] || '7OS-PE-STATUS-' + value[1];
    }
    else if (line.indexOf('[pe][error]') !== -1) code = '7OS-PE-LOAD-001';
    else if (line.indexOf('no tiene') !== -1) code = '7OS-EXPORT-001';
    else if (line.indexOf('FALTA') !== -1) code = '7OS-IMPORT-001';
    if ((value = line.match(/\bmodule=([^ ]+)/))) subject = value[1];
    else if ((value = line.match(/NEEDS ([^|]+)/))) subject = value[1];
    else if ((value = line.match(/\bmod=([^ ]+)/))) subject = value[1];
    add(code + ' · ' + subject, line, true);
  });
  add('PE status reference', '1 Not PE · 2 Not x86-64 · 3 No memory · 4 Bad section · 5 Bad relocation · 6 Bad import · 7 Bad TLS.', false);
  add('Runtime compatibility report', '/data/7osloader-report.txt contains the full compatibility report and loader log.', false);
}
function render() {""", "render function")

html = replace_once(html,
    "  showList('modsList', mods.mods, [pressMod, pressAuto, erase], showMod);",
    """  showList('modsList', mods.mods.filter(isMod), [pressMod, pressAuto, erase], showMod);
  renderLibrary();
  renderDiagnostics();""", "filtered mod list")

html = replace_once(html, "press('usbBack', goHome);", """press('usbBack', goHome);
press('libraryBack', goHome);
press('diagBack', goHome);
$('librarySearch').addEventListener('input', renderLibrary);
var libraryButton = button('Mod Library', function () {
  open('library');
}, '');
libraryButton.className = 'corner';
libraryButton.style.right = '22rem';
$('toUsb').parentNode.insertBefore(libraryButton, $('toUsb'));
var diagnosticsButton = button('Diagnostics', function () {
  open('diagnostics');
}, '');
diagnosticsButton.className = 'corner';
diagnosticsButton.style.right = '39rem';
$('toUsb').parentNode.insertBefore(diagnosticsButton, $('toUsb'));""", "navigation controls")

# The original author's credit stays on screen (GPL-3.0)
if 'class="about"' not in html:
    html = replace_once(html, "</body>",
        '<p style="position:fixed;right:2rem;bottom:.5rem;margin:0;font-size:1.3rem;color:#ccc">'
        'Based on VIModLoader by flashierpeak &middot; GPL-3.0</p>\n</body>', "credit")

open(PAGE, "w", encoding="utf-8").write(html)
print("7OSML library and diagnostics ready")

# One report file (also put on the USB drive), and the build date on the menu
import datetime

REPORT = r"""
static void report_list(FILE* out, const char* title, const char* folder) {
    fprintf(out, "\n== %s ==\n", title);
    DIR* d = opendir(folder);
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d)))
        if (e->d_name[0] != '.') fprintf(out, "%s\n", e->d_name);
    closedir(d);
}
static void write_report(const char* path, const char* mods, const char* off, const char* log) {
    FILE* out = fopen(path, "w");
    if (!out) return;
    fprintf(out, "7OSML report. Built %s %s\n", __DATE__, __TIME__);
    report_list(out, "Mods folder", mods);
    report_list(out, "Turned off", off);
    fprintf(out, "\n== Log ==\n");
    FILE* in = log ? fopen(log, "r") : NULL;
    if (in) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out);
        fclose(in);
    }
    fclose(out);
}
"""
with open("payload/usbsync.h", "a", encoding="utf-8") as f:
    f.write(REPORT)

PATH = "payload/loader.c"
s = open(PATH, encoding="utf-8").read()
swap('    printf("time: reading the mods %lld ms\\n", (long long)now_ms() - read_from);\n',
     '    printf("time: reading the mods %lld ms\\n", (long long)now_ms() - read_from);\n'
     '#ifdef SAY_PATH\n'
     '    const char* const log_at = SAY_PATH;\n'
     '#else\n'
     '    const char* const log_at = NULL;\n'
     '#endif\n'
     '    write_report("/data/7osloader-report.txt", MODS_HOME, "/data/" MODS_FOLDER "-apagados", log_at);\n'
     '    for (int i = 0; i < USB_DRIVES; i++) {\n'
     '        char at[64];\n'
     '        struct stat there;\n'
     '        snprintf(at, sizeof at, "/mnt/usb%d/" MODS_FOLDER, i);\n'
     '        if (stat(at, &there)) continue;\n'
     '        snprintf(at, sizeof at, "/mnt/usb%d/7os-report.txt", i);\n'
     '        write_report(at, MODS_HOME, "/data/" MODS_FOLDER "-apagados", log_at);\n'
     '    }\n')
open(PATH, "w", encoding="utf-8").write(s)

stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%d %b %H:%M UTC")
edit("payload/screen/page.html", [("</body>",
     '<p style="position:fixed;left:2rem;bottom:.5rem;margin:0;font-size:1.3rem;color:#ccc">Build ' + stamp + '</p>\n</body>')])
print("Report and build date ready")

# Compatibility doctor: what a mod asked for that the loader lacks, gathered at the top of the report
edit("port/pe/win_module.cpp", [
    ('"[pe] FALTA %s!%s: el mod la ha llamado"', '"[7OS-PE-002] MISSING %s!%s: the mod called it"'),
    ('"[pe] el mod busca el modulo %s, que no esta"', '"[7OS-PE-003] MISSING module %s: the mod looked for it"'),
    ('"[pe] %s no tiene %s"', '"[7OS-PE-004] MISSING in %s: %s"'),
])

DOCTOR = r"""    fprintf(out, "\n== What mods asked for and did not get ==\n");
    FILE* scan = log ? fopen(log, "r") : NULL;
    if (scan) {
        char line[512];
        int found = 0;
        while (found < 200 && fgets(line, sizeof line, scan))
            if (strstr(line, "MISSING") || strstr(line, "NEEDS ") || strstr(line, "[pe][error]") || strstr(line, "[diagnostic]") || strstr(line, "no tiene") || strstr(line, "FALTA")) fputs(line, out), found++;
        if (!found) fprintf(out, "Nothing recorded so far.\n");
        fclose(scan);
    }
    fprintf(out, "\n== Log ==\n");
"""
edit("payload/usbsync.h", [('    fprintf(out, "\\n== Log ==\\n");\n', DOCTOR)])

# Save the report again every minute while the game runs, so calls made during play are in it
AGAIN = r"""static void save_reports(void) {
#ifdef SAY_PATH
    const char* const log_at = SAY_PATH;
#else
    const char* const log_at = NULL;
#endif
    write_report("/data/7osloader-report.txt", MODS_HOME, "/data/" MODS_FOLDER "-apagados", log_at);
    for (int i = 0; i < 8; i++) {
        char at[64];
        struct stat there;
        snprintf(at, sizeof at, "/mnt/usb%d/" MODS_FOLDER, i);
        if (stat(at, &there)) continue;
        snprintf(at, sizeof at, "/mnt/usb%d/7os-report.txt", i);
        write_report(at, MODS_HOME, "/data/" MODS_FOLDER "-apagados", log_at);
    }
}
"""
edit("payload/loader.c", [
    ("static void starts_good(void) {\n", AGAIN + "static void starts_good(void) {\n"),
    ("if (now_ms() - g_born >= STARTS_GOOD_MS) starts_good();",
     "if (now_ms() - g_born >= STARTS_GOOD_MS) {\n"
     "                starts_good();\n"
     "                static uint64_t reported;\n"
     "                if (now_ms() - reported >= 60000) reported = now_ms(), save_reports();\n"
     "            }"),
])
print("Compatibility doctor ready")

# Faster first copy: small files are copied four at a time
PARALLEL = r"""static void sync_add(struct SyncJob* job, const char* from, const char* to, const struct stat* st) {
    if (job->queued == job->room) {
        const int room = job->room ? job->room * 2 : 256;
        struct SyncItem* more = realloc(job->list, (size_t)room * sizeof *more);
        if (!more) { if (sync_file(from, to, st, job)) job->failed = 1; return; }
        job->list = more, job->room = room;
    }
    struct SyncItem* it = &job->list[job->queued];
    it->from = strdup(from), it->to = strdup(to), it->st = *st;
    if (!it->from || !it->to) { job->failed = 1; free(it->from); free(it->to); return; }
    job->queued++;
}
struct SyncCrew { struct SyncJob* job; pthread_mutex_t lock; int next; };
static void* sync_worker(void* arg) {
    struct SyncCrew* crew = arg;
    for (;;) {
        pthread_mutex_lock(&crew->lock);
        const int i = crew->next < crew->job->queued ? crew->next++ : -1;
        pthread_mutex_unlock(&crew->lock);
        if (i < 0) return NULL;
        struct SyncItem* it = &crew->job->list[i];
        struct SyncJob mine;
        memset(&mine, 0, sizeof mine);
        mine.copy = 1;
        const int bad = sync_file(it->from, it->to, &it->st, &mine);
        pthread_mutex_lock(&crew->lock);
        struct SyncJob* job = crew->job;
        job->done += mine.done;
        if (bad) job->failed = 1;
        if (job->progress && time(NULL) - job->told >= 10) job->told = time(NULL), job->progress(job->done, job->files);
        pthread_mutex_unlock(&crew->lock);
    }
}
/* Copies what is waiting. Returns non-zero if anything failed. */
static int sync_flush(struct SyncJob* job) {
    struct SyncCrew crew = {job, PTHREAD_MUTEX_INITIALIZER, 0};
    pthread_t threads[3];
    int started = 0;
    while (started < 3 && job->queued > 1 && !pthread_create(&threads[started], NULL, sync_worker, &crew)) started++;
    sync_worker(&crew);
    for (int i = 0; i < started; i++) pthread_join(threads[i], NULL);
    pthread_mutex_destroy(&crew.lock);
    for (int i = 0; i < job->queued; i++) free(job->list[i].from), free(job->list[i].to);
    free(job->list);
    job->list = NULL, job->queued = job->room = 0;
    return job->failed;
}

"""
edit("payload/usbsync.h", [
    ("#include <dirent.h>\n", "#include <dirent.h>\n#include <pthread.h>\n#include <stdlib.h>\n"),
    ("struct SyncJob {\n", "struct SyncItem { char *from, *to; struct stat st; };\nstruct SyncJob {\n"
     "    int parallel, failed, queued, room;\n    struct SyncItem* list;\n"),
    ("    static char buf[1 << 20];\n",
     "    char* const buf = malloc(1 << 20);\n    if (!buf) { close(in); close(out); unlink(part); return -1; }\n"),
    ("read(in, buf, sizeof buf)", "read(in, buf, 1 << 20)"),
    ("    if (n < 0) bad = 1;\n", "    free(buf);\n    if (n < 0) bad = 1;\n"),
    ("/* off: where turned-off mods live", PARALLEL + "/* off: where turned-off mods live"),
    ("else if (S_ISREG(st.st_mode) && sync_file(a, b, &st, job)) bad = -1;",
     "else if (S_ISREG(st.st_mode)) {\n"
     "            if (job->copy && job->parallel && st.st_size < (4 << 20)) sync_add(job, a, b, &st);\n"
     "            else if (sync_file(a, b, &st, job)) bad = -1;\n"
     "        }"),
])
edit("payload/loader.c", [
    ("job.copy = 1, job.progress = sync_progress, job.told = time(NULL);\n",
     "job.copy = 1, job.progress = sync_progress, job.told = time(NULL);\n"
     "            job.parallel = stat(\"/data/7osloader-one-at-a-time.txt\", &st) != 0;\n"),
    ('            bad = sync_folder(from, MODS_HOME, "/data/" MODS_FOLDER "-apagados", &job);\n',
     '            bad = sync_folder(from, MODS_HOME, "/data/" MODS_FOLDER "-apagados", &job);\n'
     '            if (sync_flush(&job)) bad = -1;\n'),
])

# Say exactly what each mod asks for that the loader does not have
edit("port/pe/win_module.cpp", [
    ("void* resolve_import(const char* dll, const char* name, uint32_t ordinal) {\n",
     "void* resolve_import(const char* dll, const char* name, uint32_t ordinal) {\n"
     "    if (name && !find_windows(name) && !find_row(*vicehook_table(), name)) logf(\"[pe] NEEDS %s|%s!%s\", vp_loading_mod, dll, name);\n"),
])
s = open("port/pe/win_module.cpp", encoding="utf-8").read()
last = s.rindex("#include ")
cut = s.index("\n", last) + 1
open("port/pe/win_module.cpp", "w", encoding="utf-8").write(s[:cut] + 'extern "C" { const char* vp_loading_mod = ""; }\n' + s[cut:])
s = open("port/pe/loader.cpp", encoding="utf-8").read()
last = s.rindex("#include ")
cut = s.index("\n", last) + 1
open("port/pe/loader.cpp", "w", encoding="utf-8").write(s[:cut] + 'extern "C" const char* vp_loading_mod;\n' + s[cut:])
edit("port/pe/loader.cpp", [("    const Status s = put(c, &image);\n", "    vp_loading_mod = name;\n    const Status s = put(c, &image);\n")])

# Show it under the mod in the menu
NEEDS = r"""std::string plain(const std::string& file) {
    std::string out = file.substr(0, file.rfind('.'));
    for (char& c : out) {
        if (c == '_' || c == '-') c = ' ';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}
std::string needs_of(const Unit& mod) {
    FILE* f = fopen("/data/7osloader/7OSML.log", "r");
    if (!f) return "";
    std::vector<std::string> wanted;
    for (const std::string& module : mod.modules) wanted.push_back(plain(module));
    for (const std::string& piece : mod.pieces)
        if (rules_is_code(piece.c_str())) wanted.push_back(plain(piece));
    if (wanted.empty()) wanted.push_back(plain(mod.name + ".x"));
    std::vector<std::string> found;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char* at = strstr(line, "NEEDS ");
        char* bar = at ? strchr(at, '|') : nullptr;
        if (!bar) continue;
        *bar = 0, bar[1 + strcspn(bar + 1, "\r\n")] = 0;
        bool match = false;
        for (const std::string& key : wanted) match = match || plain(at + 6) == key;
        if (!match) continue;
        bool had = false;
        for (const std::string& one : found) had = had || one == bar + 1;
        if (!had) found.push_back(bar + 1);
    }
    fclose(f);
    std::string out;
    for (size_t i = 0; i < found.size() && i < 3; i++) out += (i ? ", " : "Needs: ") + found[i];
    if (found.size() > 3) out += " and " + std::to_string(found.size() - 3) + " more (see report)";
    return out;
}
}

"""
edit("payload/manage/manage.cpp", [
    ("void publish() {\n", NEEDS + "void publish() {\n"),
    ("        for (Row& r : *list) if (r.unit.kind == Kind::Code) r.unit.name = tidy_name(r.unit.name);\n",
     "        for (Row& r : *list) if (r.unit.kind == Kind::Code) {\n"
     "            r.unit.name = tidy_name(r.unit.name);\n"
     "            const std::string need = needs_of(r.unit);\n"
     "            if (!need.empty()) r.unit.version += (r.unit.version.empty() ? \"\" : \" \\xc2\\xb7 \") + need;\n"
     "        }\n"),
])
page = open("payload/screen/page.html", encoding="utf-8").read()
for a, b in [("(m.version ? ' · v' + m.version : '')", "(m.version ? ' · ' + (m.version.indexOf('Needs') ? 'v' : '') + m.version : '')"),
             ("(m.version ? ' \\u00b7 v' + m.version : '')", "(m.version ? ' \\u00b7 ' + (m.version.indexOf('Needs') ? 'v' : '') + m.version : '')")]:
    page = page.replace(a, b)
open("payload/screen/page.html", "w", encoding="utf-8").write(page)
print("Faster copy and per-mod needs ready")


# Compile the generated helper implementation into the payload.
# These prototypes are required because loader.c calls the helpers before
# the generated implementation is included at the end of the translation unit.
PATH = "payload/loader.c"
s = open(PATH, encoding="utf-8").read()
anchor = 'extern const uint8_t vp_host_begin[], vp_host_end[];\n'
prototypes = (
    'extern const uint8_t vp_host_begin[], vp_host_end[];\n'
    'static int approve_gate(const char*, const char*, const char*);\n'
    'static int undo_new(const char*, const char*, const char*);\n'
    'static int turn_off_newest(const char*, const char*, char*, size_t);\n'
    'static void save_good(const char*, const char*);\n'
    'static void write_report(const char*, const char*, const char*, const char*);\n'
    'static int sync_is_mod(const char*);\n'
    'static int sync_mkdirs(const char*);\n'
)
if 'static int approve_gate(const char*, const char*, const char*);' not in s:
    if s.count(anchor) != 1:
        raise SystemExit("customize.py: cannot place generated helper declarations")
    s = s.replace(anchor, prototypes)
if '#include "usbsync.h"' not in s:
    s = s.rstrip() + '\n\n#ifdef MODS_FOLDER\n#include "usbsync.h"\n#endif\n'
open(PATH, "w", encoding="utf-8").write(s)
print("Generated helper implementation linked into loader")
