/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef BOTTLE_VOD_QUALITY_H
#define BOTTLE_VOD_QUALITY_H
#define VOD_VARIANTS 64
typedef struct {
    int count;
    struct {
        unsigned height, fps;
        char name[32];
    } options[VOD_VARIANTS];
} VodVariants;
typedef void (*VodReady)(const VodVariants *);
void vod_lookup(const char *id, VodReady ready);
void vod_cancel(void);
const char *vod_choice(const VodVariants *variants, int selected);
int vod_self_test(void);
#endif
