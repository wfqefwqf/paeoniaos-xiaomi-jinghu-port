/* SPDX-License-Identifier: Apache-2.0 */
/* The O80 module takes uint project and a separate string project_name.
 * Validate board/project ownership (hwid.project=0x2, hwid.project_name=jinghu)
 * so a phone or other board cannot boot jinghu modules, while allowing any
 * valid jinghu hardware batch/revision instead of hardcoding a single unit. */
static int jinghu_valid_hwid_token(const char *s) {
    if (!s || !s[0]) return 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        if (!(isalnum(*p) || *p == '.' || *p == '_' || *p == '-')) return 0;
    }
    return 1;
}

static void jinghu_diag_kmsg(const char *hwid_val, const char *hwver) {
    int fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
    if (fd < 0) return;
    char line[192];
    int n = snprintf(line, sizeof(line),
                     "<6>%s-stage1-init: INFO: unregistered jinghu HWID revision (hwid_value=%s hwversion=%s), continuing boot\n",
                     PAEONIA_STAGE1_LABEL, hwid_val, hwver);
    if (n > 0 && (size_t)n < sizeof(line)) {
        ssize_t wr = write(fd, line, (size_t)n);
        (void)wr;
    }
    close(fd);
}

static int jinghu_hwid_params(const char *line, char *buf, size_t cap) {
    static const char *const names[] = {
        "hwid.project=", "hwid.project_name=", "hwid.hwid_value=", "hwid.hwversion="
    };
    char values[4][24] = {{0}};
    if (!line || !buf || !cap) return -1;
    for (const char *p = line; *p;) {
        p += strspn(p, " \t\r\n");
        size_t len = strcspn(p, " \t\r\n");
        if (!len) break;
        for (size_t i = 0; i < 4; ++i) {
            size_t prefix = strlen(names[i]);
            if (len < prefix || memcmp(p, names[i], prefix)) continue;
            size_t n = len - prefix;
            if (!n || n >= sizeof(values[i]) || values[i][0]) return -1;
            memcpy(values[i], p + prefix, n);
        }
        p += len;
    }
    if (strcmp(values[0], "0x2") || strcmp(values[1], "jinghu")) return -1;
    if (!jinghu_valid_hwid_token(values[2]) || !jinghu_valid_hwid_token(values[3])) return -1;
    if (strcmp(values[2], "0x90000") != 0 || strcmp(values[3], "2.9.0") != 0) {
        jinghu_diag_kmsg(values[2], values[3]);
    }
    int n = snprintf(buf, cap, "project=%s project_name=%s hwid_value=%s hwversion=%s",
                     values[0], values[1], values[2], values[3]);
    return n > 0 && (size_t)n < cap ? 0 : -1;
}

int stage1_load_jinghu_modules(const char *root, const char *cmdline,
                               stage1_ko_load_hook_t hook, void *ctx,
                               stage1_mod_stats_t *out) {
    static const char *const paths[] = {
#include "jinghu_module_paths.inc"
    };
    stage1_mod_stats_t stats = {0};
    if (out) *out = stats;
    char params[128];
    if (!root || !root[0] || strlen(root) > 80 ||
        jinghu_hwid_params(cmdline, params, sizeof(params))) return -1;
    for (size_t i = 0; i < sizeof(paths)/sizeof(paths[0]); ++i) {
        const char *slash = strrchr(paths[i], '/');
        const char *name = slash ? slash + 1 : paths[i];
        if (is_forbidden_stage1_ko(name)) {
            stats.skipped_forbidden++;
            continue;
        }
        int hwid = strcmp(name, "hwid.ko") == 0;
        const char *arg = hwid ? params : "";
        stats.attempted++;
        int rc = hook ? hook(paths[i], arg, ctx) : real_finit_ko(root, paths[i], arg);
        /* real_finit_ko normalizes EEXIST. Keep going to service the WDT. */
        if (rc == 0 || rc == -EEXIST) {
            stats.loaded++;
            if (hwid) stats.hwid_param_injected = 1;
            if (!strcmp(name, "dw_wdt.ko")) stats.dw_wdt_loaded = 1;
        }
    }
    if (out) *out = stats;
    return stats.attempted == stats.loaded && stats.dw_wdt_loaded &&
           stats.hwid_param_injected && !stats.skipped_forbidden ? 0 : -1;
}
