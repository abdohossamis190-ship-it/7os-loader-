#pragma once
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>

#ifndef GAME_SYSCTL
#define GAME_SYSCTL sysctl
#endif
#define GAME_LEAVING 0x2000L
#define GAME_ZOMBIE 5

static int game_gone(int pid) {
    static union { uint8_t raw[8192]; uint64_t align; } room;
    struct kinfo_proc k;
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, pid};
    size_t n = sizeof room.raw;
    if (GAME_SYSCTL(mib, 4, room.raw, &n, 0, 0)) return errno == ESRCH;
    if (!n) return 1;
    memset(&k, 0, sizeof k);
    memcpy(&k, room.raw, n < sizeof k ? n : sizeof k);
    return k.ki_pid == pid && (k.ki_stat == GAME_ZOMBIE || (k.ki_flag & GAME_LEAVING));
}
