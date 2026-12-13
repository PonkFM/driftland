/* SPDX-License-Identifier: GPL-3.0-only */
/* The FM-1 starts the audio interrupt before app_main (platform.c): render audio first, as the device does, then run
 * the app on the host as usual. A crash or a sanitizer report here is a crash at boot on the FM-1. */
#define main host_main
#include "../firmware/src/driftland.c"
#undef main
int main(int argc, char **argv)
{
    static int32_t blk[2u * HALF_FRAMES];
    uint32_t k;
    for (k = 0; k < 200u; k++) { memset(blk, 0, sizeof blk); app_audio(blk, HALF_FRAMES); }   /* ~1 s before app_main */
    printf("boot order: 200 audio blocks before app_main, fine\n");
    return host_main(argc, argv);
}
