/* SPDX-License-Identifier: GPL-3.0-or-later
 * Use the bundled CLI's normalized playlist. Only resolution and rate
 * leave the parser. Never copy playlist URLs into the UI or the log.
 */
#include "vod-quality.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static void insert(VodVariants *v, unsigned height, unsigned fps) {
    if (v->count >= VOD_VARIANTS || !height || height > 16384 || fps > 1000)
        return;
    int pos = 0;
    while (pos < v->count) {
        if (height == v->options[pos].height && fps == v->options[pos].fps)
            return;
        if (height > v->options[pos].height ||
            (height == v->options[pos].height && fps > v->options[pos].fps))
            break;
        pos++;
    }
    memmove(v->options + pos + 1, v->options + pos,
            (size_t)(v->count - pos) * sizeof v->options[0]);
    v->options[pos].height = height;
    v->options[pos].fps = fps;
    if (fps)
        snprintf(v->options[pos].name, sizeof v->options[pos].name, "%up%u", height, fps);
    else
        snprintf(v->options[pos].name, sizeof v->options[pos].name, "%up", height);
    v->count++;
}

static unsigned number(const char **cursor) {
    const char *p = *cursor;
    unsigned n = 0;
    while (*p >= '0' && *p <= '9') {
        if (n > 100000) return 0;
        n = n * 10 + (unsigned)(*p++ - '0');
    }
    *cursor = p;
    return n;
}

/* CLI 1.56.7 prefers a numeric stable variant id, otherwise it
 * matches by height and FPS. Parse decimals independently of locale. */
static void stream(VodVariants *v, const char *line) {
    const char *res = strstr(line, "RESOLUTION=");
    if (!res) return;
    res += strlen("RESOLUTION=");
    unsigned w = number(&res);
    if (!w || *res != 'x') return;
    ++res;
    unsigned h = number(&res), fps = 0;
    if (!h || (*res && *res != ',' && *res != '\r')) return;
    const char *stable = strstr(line, "STABLE-VARIANT-ID=\"");
    if (stable) {
        stable += strlen("STABLE-VARIANT-ID=\"");
        unsigned height = number(&stable);
        if (height && *stable == 'p') {
            ++stable;
            unsigned rate = number(&stable);
            if (*stable == '"' && rate > 0) {
                insert(v, height, rate);
                return;
            }
        }
    }
    const char *f = strstr(line, "FRAME-RATE=");
    if (f) {
        f += strlen("FRAME-RATE=");
        unsigned whole = number(&f);
        if (whole > 1000) return;
        unsigned fraction = (*f == '.' && f[1] >= '0' && f[1] <= '9') ? (unsigned)(f[1]-'0') : 0;
        fps = (unsigned)nearbyint((whole + fraction / 10.0) / 10.0) * 10;
    }
    insert(v, h, fps);
}

static void parse(VodVariants *v, const char *data) {
    static const char tag[] = "#EXT-X-STREAM-INF:";
    memset(v, 0, sizeof *v);
    while (data && *data) {
        const char *end = strchr(data, '\n');
        size_t len = end ? (size_t)(end-data) : strlen(data);
        if (len >= sizeof(tag)-1 && len < 8192 && !memcmp(data, tag, sizeof(tag)-1)) {
            char line[8192];
            memcpy(line, data, len);
            line[len] = '\0';
            stream(v, line);
        }
        data = end ? end+1 : NULL;
    }
}

const char *vod_choice(const VodVariants *variants, int selected) {
    if (selected <= 0 || selected > variants->count) return "best";
    return variants->options[selected-1].name;
}

int vod_self_test(void) {
    VodVariants v;
    parse(&v, "#EXTM3U\r\n"
          "#EXT-X-STREAM-INF:RESOLUTION=1280x720,FRAME-RATE=59.94\r\n"
          "#EXT-X-STREAM-INF:RESOLUTION=1920x1080,FRAME-RATE=60\n"
          "#EXT-X-STREAM-INF:RESOLUTION=1280x720,FRAME-RATE=60\n"
          "#EXT-X-STREAM-INF:CODECS=\"mp4a.40.2\"\n"
          "#EXT-X-STREAM-INF:RESOLUTION=854x480,FRAME-RATE=29.97\n"
          "#EXT-X-STREAM-INF:RESOLUTION=640x360,STABLE-VARIANT-ID=\"360p30\"");
    if (v.count != 4 || strcmp(vod_choice(&v,0),"best") ||
        strcmp(vod_choice(&v,1),"1080p60") || strcmp(vod_choice(&v,2),"720p60") ||
        strcmp(vod_choice(&v,3),"480p30") || strcmp(vod_choice(&v,4),"360p30") ||
        strcmp(vod_choice(&v,5),"best")) return 1;
    parse(&v, "#EXTM3U\n#EXT-X-STREAM-INF:RESOLUTION=bad\n");
    if (v.count || strcmp(vod_choice(&v,-1),"best")) return 1;
    puts("TwitchVODownloader quality selection OK");
    return 0;
}

#ifdef VOD_TEST_ONLY
int main(void) { return vod_self_test(); }
#else
#include <gio/gio.h>
#ifndef VOD_CLI
#define VOD_CLI "/app/bin/TwitchDownloaderCLI"
#endif

typedef struct {
    GSubprocess *child;
    guint timer;
    VodReady ready;
} Lookup;
static Lookup *pending;

static gboolean expired(gpointer data) {
    Lookup *job = data;
    job->timer = 0;
    g_subprocess_force_exit(job->child);
    return G_SOURCE_REMOVE;
}

void vod_cancel(void) {
    if (!pending) return;
    Lookup *old = pending;
    pending = NULL;
    if (old->timer) g_source_remove(old->timer);
    old->timer = 0;
    g_subprocess_force_exit(old->child);
}

static void completed(GObject *source, GAsyncResult *result, gpointer data) {
    Lookup *job = data;
    char *text = NULL;
    gboolean ok = g_subprocess_communicate_utf8_finish(job->child, result, &text, NULL, NULL);
    if (job->timer) g_source_remove(job->timer);
    if (job == pending) {
        pending = NULL;
        VodVariants variants;
        parse(&variants, ok && g_subprocess_get_successful(job->child) ? text : NULL);
        job->ready(&variants);
    }
    g_free(text);
    g_object_unref(job->child);
    g_free(job);
}

void vod_lookup(const char *id, VodReady ready) {
    vod_cancel();
    GSubprocess *child = g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE |
                                         G_SUBPROCESS_FLAGS_STDERR_SILENCE,
                                         NULL, VOD_CLI, "info", "--id", id,
                                         "--format", "M3U8", NULL);
    if (!child) {
        VodVariants empty = {0};
        ready(&empty);
        return;
    }
    Lookup *job = g_new0(Lookup,1);
    job->child = child;
    job->ready = ready;
    pending = job;
    job->timer = g_timeout_add_seconds(20, expired, job);
    g_subprocess_communicate_utf8_async(child, NULL, NULL, completed, job);
}
#endif
