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

static int sync_file(const char* from, const char* to, const struct stat* src, struct SyncJob* job) {
    struct stat dst;
    if (!stat(to, &dst) && dst.st_size == src->st_size && dst.st_mtime >= src->st_mtime) return 0;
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

/* off: where turned-off mods live; only checked at the top level */
static int sync_folder(const char* from, const char* to, const char* off, struct SyncJob* job) {
    DIR* d = opendir(from);
    if (!d) return -1;
    if (job->copy) mkdir(to, 0777);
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
        if (S_ISDIR(st.st_mode)) { if (sync_folder(a, b, NULL, job)) bad = -1; }
        else if (S_ISREG(st.st_mode) && sync_file(a, b, &st, job)) bad = -1;
    }
    closedir(d);
    return bad;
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
    for (int i = 0; i < USB_DRIVES; i++) {
        char from[64], flag[96];
        struct stat st;
        snprintf(from, sizeof from, "/mnt/usb%d/" MODS_FOLDER, i);
        if (stat(from, &st) || !S_ISDIR(st.st_mode)) continue;
        snprintf(flag, sizeof flag, "%s/no-copy.txt", from);
        if (!stat(flag, &st)) continue; /* read straight from USB */
        struct SyncJob job;
        memset(&job, 0, sizeof job);
        notice("7os Loader: checking your USB mods.");
        int bad = sync_folder(from, MODS_HOME, "/data/" MODS_FOLDER "-apagados", &job);
        if (!bad && !sync_fits(MODS_HOME, job.bytes)) {
            notice("7os Loader: not enough space to copy (%d MB needed). Reading from USB.", (int)((job.bytes + SYNC_SPARE) >> 20));
            continue;
        }
        if (!bad) {
            job.copy = 1, job.progress = sync_progress, job.told = time(NULL);
            if (job.files) notice("7os Loader: copying %d files from USB.", job.files);
            bad = sync_folder(from, MODS_HOME, "/data/" MODS_FOLDER "-apagados", &job);
        }
        if (bad) { notice("7os Loader: could not copy everything. Reading from USB."); continue; }
        g_usb_copied[i] = 1;
        notice("7os Loader: USB ready, %d files copied.", job.done);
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
swap('#include "gamebox.h"\n', '#include "gamebox.h"\n#include "usbsync.h"\nstatic int g_usb_copied[8];\n')
swap('#define MOD_ROOTS (USB_DRIVES + 1)\n', '#define MOD_ROOTS (USB_DRIVES + 1)\n' + CALL)
swap('if (is_folder(usb[i]))', 'if (!g_usb_copied[i] && is_folder(usb[i]))')
swap('        const char* roots[MOD_ROOTS];\n        tell_needs(', '        sync_usb();\n        const char* roots[MOD_ROOTS];\n        tell_needs(')
swap('    starts_write(g_starts = n + 1);\n', SAFE + '    starts_write(g_starts = n + 1);\n')
open("payload/loader.c", "w", encoding="utf-8").write(s)

# Show only mods in the list: hide leftover folders
p = "payload/screen/page.html"
edit(p, [
    ("showList('modsList', mods.mods, ", "showList('modsList', mods.mods.filter(isMod), "),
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
