/*
 * aorus-ctl.c - Gigabyte Aorus laptop embedded controller CLI
 *
 * Wraps the sysfs interface exposed by the aorus_laptop kernel module:
 * https://github.com/tangalbert919/gigabyte-laptop-wmi
 *
 * Build:  gcc -O2 -Wall -Wextra -o aorus-ctl aorus-ctl.c
 * Usage:  aorus-ctl <command> [value]
 *         aorus-ctl --help
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <limits.h>

/* sysfs base path */
#define SYSFS_BASE          "/sys/devices/platform/aorus_laptop"
#define SYSFS_NODE(n)       SYSFS_BASE "/" n

/* sysfs nodes */
#define NODE_FAN_MODE       SYSFS_NODE("fan_mode")
#define NODE_FAN_SPEED      SYSFS_NODE("fan_custom_speed")
#define NODE_FAN_CURVE_IDX  SYSFS_NODE("fan_curve_index")
#define NODE_FAN_CURVE_DATA SYSFS_NODE("fan_curve_data")
#define NODE_CHARGE_MODE    SYSFS_NODE("charge_mode")
#define NODE_CHARGE_LIMIT   SYSFS_NODE("charge_limit")
#define NODE_BATTERY_CYCLE  SYSFS_NODE("battery_cycle")
#define NODE_GPU_BOOST      SYSFS_NODE("gpu_boost")
#define NODE_USB_S3         SYSFS_NODE("usb_charge_s3_toggle")
#define NODE_USB_S4         SYSFS_NODE("usb_charge_s4_toggle")

/* fan mode values */
#define FAN_MODE_COUNT      6
static const char *FAN_MODE_NAMES[FAN_MODE_COUNT] = {
    "normal", "silent", "gaming", "custom", "auto", "fixed"
};

/* valid ranges */
#define FAN_SPEED_MIN       25
#define FAN_SPEED_MAX       100
#define FAN_SPEED_STEP      5
#define FAN_CURVE_IDX_MIN   0
#define FAN_CURVE_IDX_MAX   14     /* only 15 indices modifiable */
#define FAN_CURVE_TEMP_MIN  0
#define FAN_CURVE_TEMP_MAX  100
#define FAN_CURVE_SPD_MIN   0
#define FAN_CURVE_SPD_MAX   255
#define CHARGE_LIMIT_MIN    60
#define CHARGE_LIMIT_MAX    100
#define CHARGE_MODE_NORMAL  0
#define CHARGE_MODE_CUSTOM  1

/* consistent buffer size for all sysfs reads */
#define SYSFS_BUF_SIZE      128

/* ── helpers ─────────────────────────────────────────────────────────────── */

static int parse_int(const char *s, long *out) {
    if (!s || *s == '\0') return -1;
    char *end;
    errno = 0;
    long val = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') return -1;
    *out = val;
    return 0;
}

/* ── sysfs helpers ───────────────────────────────────────────────────────── */

static int sysfs_read(const char *path, char *buf, size_t len) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "Cannot read %s: %s\n", path, strerror(errno));
        return -1;
    }
    if (!fgets(buf, (int)len, f)) {
        fclose(f);
        fprintf(stderr, "Cannot read value from %s\n", path);
        return -1;
    }
    fclose(f);
    buf[strcspn(buf, "\n")] = '\0';
    return 0;
}

static int sysfs_write(const char *path, const char *value) {
    FILE *f = fopen(path, "w");
    if (!f) {
        fprintf(stderr, "Cannot write %s: %s\n  (try running with sudo)\n",
                path, strerror(errno));
        return -1;
    }
    int ret = fputs(value, f);
    fclose(f);
    if (ret < 0) {
        fprintf(stderr, "Write failed to %s\n", path);
        return -1;
    }
    return 0;
}

static int sysfs_read_int(const char *path, int *out) {
    char buf[SYSFS_BUF_SIZE];
    if (sysfs_read(path, buf, sizeof(buf)) < 0) return -1;
    long val;
    if (parse_int(buf, &val) < 0) {
        fprintf(stderr, "Unexpected value from %s: '%s'\n", path, buf);
        return -1;
    }
    *out = (int)val;
    return 0;
}

static int sysfs_write_int(const char *path, int value) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", value);
    return sysfs_write(path, buf);
}

/* ── commands ────────────────────────────────────────────────────────────── */

static int cmd_status(void) {
    char buf[SYSFS_BUF_SIZE];
    int val;

    printf("=== Aorus Laptop Status ===\n\n");

    if (sysfs_read_int(NODE_FAN_MODE, &val) == 0) {
        const char *name = (val >= 0 && val < FAN_MODE_COUNT)
                         ? FAN_MODE_NAMES[val] : "unknown";
        printf("Fan mode:        %d (%s)\n", val, name);
    }
    if (sysfs_read(NODE_FAN_SPEED, buf, sizeof(buf)) == 0)
        printf("Fan speed:       %s%%\n", buf);
    if (sysfs_read_int(NODE_CHARGE_MODE, &val) == 0)
        printf("Charge mode:     %d (%s)\n", val,
               val == CHARGE_MODE_CUSTOM ? "custom" : "normal");
    if (sysfs_read(NODE_CHARGE_LIMIT, buf, sizeof(buf)) == 0)
        printf("Charge limit:    %s%%\n", buf);
    if (sysfs_read(NODE_BATTERY_CYCLE, buf, sizeof(buf)) == 0)
        printf("Battery cycles:  %s\n", buf);
    if (sysfs_read_int(NODE_GPU_BOOST, &val) == 0)
        printf("GPU boost:       %s\n", val ? "on" : "off");
    if (sysfs_read_int(NODE_USB_S3, &val) == 0)
        printf("USB charge S3:   %s\n", val ? "on" : "off");
    if (sysfs_read_int(NODE_USB_S4, &val) == 0)
        printf("USB charge S4:   %s\n", val ? "on" : "off");

    return 0;
}

static int cmd_fan_mode(const char *arg) {
    if (!arg) {
        int val;
        if (sysfs_read_int(NODE_FAN_MODE, &val) < 0) return -1;
        const char *name = (val >= 0 && val < FAN_MODE_COUNT)
                         ? FAN_MODE_NAMES[val] : "unknown";
        printf("%d (%s)\n", val, name);
        return 0;
    }

    int mode = -1;
    for (int i = 0; i < FAN_MODE_COUNT; i++)
        if (strcmp(arg, FAN_MODE_NAMES[i]) == 0) { mode = i; break; }

    if (mode < 0) {
        long v;
        if (parse_int(arg, &v) < 0) {
            fprintf(stderr, "Invalid fan mode '%s'. Valid: 0-5 or name.\n", arg);
            fprintf(stderr, "Names:");
            for (int i = 0; i < FAN_MODE_COUNT; i++)
                fprintf(stderr, " %s(%d)", FAN_MODE_NAMES[i], i);
            fprintf(stderr, "\n");
            return -1;
        }
        mode = (int)v;
    }

    if (mode < 0 || mode >= FAN_MODE_COUNT) {
        fprintf(stderr, "Fan mode %d out of range (0-%d)\n", mode, FAN_MODE_COUNT - 1);
        return -1;
    }

    /*
     * Always pass through normal mode (0) before switching to the target mode.
     * The kernel driver requires this to properly transition between modes,
     * especially when switching into or out of custom/auto/fixed.
     */
    if (mode != 0) {
        if (sysfs_write_int(NODE_FAN_MODE, 0) < 0) return -1;
    }
    if (sysfs_write_int(NODE_FAN_MODE, mode) < 0) return -1;
    printf("Fan mode set to %d (%s)\n", mode, FAN_MODE_NAMES[mode]);
    return 0;
}

static int cmd_fan_speed(const char *arg) {
    if (!arg) {
        char buf[SYSFS_BUF_SIZE];
        if (sysfs_read(NODE_FAN_SPEED, buf, sizeof(buf)) < 0) return -1;
        printf("%s%%\n", buf);
        return 0;
    }

    long speed;
    if (parse_int(arg, &speed) < 0) {
        fprintf(stderr, "Invalid fan speed '%s': not a number\n", arg);
        return -1;
    }
    if (speed < FAN_SPEED_MIN || speed > FAN_SPEED_MAX || speed % FAN_SPEED_STEP != 0) {
        fprintf(stderr, "Invalid fan speed %ld. Must be %d-%d in steps of %d.\n",
                speed, FAN_SPEED_MIN, FAN_SPEED_MAX, FAN_SPEED_STEP);
        return -1;
    }

    if (sysfs_write_int(NODE_FAN_SPEED, (int)speed) < 0) return -1;
    printf("Fan speed set to %ld%% (enable auto or fixed mode to take effect)\n", speed);
    return 0;
}

static int read_curve_point(int idx, int *temp_out, int *spd_out) {
    char buf[SYSFS_BUF_SIZE];
    if (sysfs_write_int(NODE_FAN_CURVE_IDX, idx) < 0) return -1;
    if (sysfs_read(NODE_FAN_CURVE_DATA, buf, sizeof(buf)) < 0) return -1;
    int temp, spd;
    if (sscanf(buf, "%d %d", &temp, &spd) != 2) {
        fprintf(stderr, "Unexpected fan curve data format: '%s'\n", buf);
        return -1;
    }
    *temp_out = temp;
    *spd_out  = spd;
    return 0;
}

static int write_curve_point(int idx, int temp, int spd) {
    if (temp < FAN_CURVE_TEMP_MIN || temp > FAN_CURVE_TEMP_MAX) {
        fprintf(stderr, "Index %d: temperature %d out of range (%d-%d)\n",
                idx, temp, FAN_CURVE_TEMP_MIN, FAN_CURVE_TEMP_MAX);
        return -1;
    }
    if (spd < FAN_CURVE_SPD_MIN || spd > FAN_CURVE_SPD_MAX) {
        fprintf(stderr, "Index %d: speed %d out of range (%d-%d)\n",
                idx, spd, FAN_CURVE_SPD_MIN, FAN_CURVE_SPD_MAX);
        return -1;
    }

    if (sysfs_write_int(NODE_FAN_CURVE_IDX, idx) < 0) return -1;
    if (sysfs_write_int(NODE_FAN_CURVE_DATA, spd * 256 + temp) < 0) return -1;
    return 0;
}

static int cmd_fan_curve_dump(const char *path) {
    FILE *out = stdout;
    if (path) {
        out = fopen(path, "w");
        if (!out) {
            fprintf(stderr, "Cannot open '%s': %s\n", path, strerror(errno));
            return -1;
        }
    }

    fprintf(out, "# Aorus fan curve\n");
    fprintf(out, "# index  temp(C)  speed(0-255)\n");

    for (int i = FAN_CURVE_IDX_MIN; i <= FAN_CURVE_IDX_MAX; i++) {
        int temp, spd;
        if (read_curve_point(i, &temp, &spd) < 0) {
            if (path) fclose(out);
            return -1;
        }
        fprintf(out, "%d %d %d\n", i, temp, spd);
    }

    if (path) {
        fclose(out);
        printf("Fan curve dumped to %s\n", path);
    }
    return 0;
}

static int cmd_fan_curve_load(const char *path) {
    if (!path) {
        fprintf(stderr, "Usage: aorus-ctl fan-curve load <file>\n");
        return -1;
    }

    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "Cannot open '%s': %s\n", path, strerror(errno));
        return -1;
    }

    char line[128];
    int applied = 0;
    int lineno  = 0;

    while (fgets(line, sizeof(line), f)) {
        lineno++;
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;

        int idx, temp, spd;
        if (sscanf(line, "%d %d %d", &idx, &temp, &spd) != 3) {
            fprintf(stderr, "Line %d: invalid format (expected: index temp speed)\n", lineno);
            fclose(f);
            return -1;
        }
        if (idx < FAN_CURVE_IDX_MIN || idx > FAN_CURVE_IDX_MAX) {
            fprintf(stderr, "Line %d: index %d out of range (%d-%d)\n",
                    lineno, idx, FAN_CURVE_IDX_MIN, FAN_CURVE_IDX_MAX);
            fclose(f);
            return -1;
        }
        if (write_curve_point(idx, temp, spd) < 0) {
            fclose(f);
            return -1;
        }
        applied++;
    }

    fclose(f);
    printf("Applied %d fan curve points from %s\n", applied, path);
    return 0;
}

static int cmd_fan_curve(const char *sub, const char *arg2, const char *arg3) {
    if (sub && strcmp(sub, "dump") == 0)
        return cmd_fan_curve_dump(arg2);

    if (sub && strcmp(sub, "load") == 0)
        return cmd_fan_curve_load(arg2);

    if (!sub) {
        char buf[SYSFS_BUF_SIZE];
        if (sysfs_read(NODE_FAN_CURVE_IDX, buf, sizeof(buf)) < 0) return -1;
        printf("Current index: %s\n", buf);
        if (sysfs_read(NODE_FAN_CURVE_DATA, buf, sizeof(buf)) < 0) return -1;
        printf("Data (temp spd): %s\n", buf);
        return 0;
    }

    long idx_l;
    if (parse_int(sub, &idx_l) < 0) {
        fprintf(stderr, "Invalid index '%s': not a number (or did you mean 'dump'/'load'?)\n", sub);
        return -1;
    }
    int idx = (int)idx_l;
    if (idx < FAN_CURVE_IDX_MIN || idx > FAN_CURVE_IDX_MAX) {
        fprintf(stderr, "Index must be %d-%d\n", FAN_CURVE_IDX_MIN, FAN_CURVE_IDX_MAX);
        return -1;
    }

    if (!arg2 || !arg3) {
        int temp, spd;
        if (read_curve_point(idx, &temp, &spd) < 0) return -1;
        printf("Index %d: %d°C / speed %d\n", idx, temp, spd);
        return 0;
    }

    long temp_l, spd_l;
    if (parse_int(arg2, &temp_l) < 0) {
        fprintf(stderr, "Invalid temperature '%s': not a number\n", arg2);
        return -1;
    }
    if (parse_int(arg3, &spd_l) < 0) {
        fprintf(stderr, "Invalid speed '%s': not a number\n", arg3);
        return -1;
    }
    if (write_curve_point(idx, (int)temp_l, (int)spd_l) < 0) return -1;
    printf("Fan curve index %d set to %ld°C / speed %ld\n", idx, temp_l, spd_l);
    return 0;
}

static int cmd_charge_mode(const char *arg) {
    if (!arg) {
        int val;
        if (sysfs_read_int(NODE_CHARGE_MODE, &val) < 0) return -1;
        printf("%d (%s)\n", val, val == CHARGE_MODE_CUSTOM ? "custom" : "normal");
        return 0;
    }

    int mode = -1;
    if (strcmp(arg, "normal") == 0)      mode = CHARGE_MODE_NORMAL;
    else if (strcmp(arg, "custom") == 0) mode = CHARGE_MODE_CUSTOM;
    else {
        long v;
        if (parse_int(arg, &v) < 0) {
            fprintf(stderr, "Invalid charge mode '%s'. Use: normal(0) or custom(1)\n", arg);
            return -1;
        }
        mode = (int)v;
    }

    if (mode != CHARGE_MODE_NORMAL && mode != CHARGE_MODE_CUSTOM) {
        fprintf(stderr, "Invalid charge mode %d. Use: normal(0) or custom(1)\n", mode);
        return -1;
    }

    if (sysfs_write_int(NODE_CHARGE_MODE, mode) < 0) return -1;
    printf("Charge mode set to %d (%s)\n", mode,
           mode == CHARGE_MODE_CUSTOM ? "custom" : "normal");
    return 0;
}

static int cmd_charge_limit(const char *arg) {
    if (!arg) {
        char buf[SYSFS_BUF_SIZE];
        if (sysfs_read(NODE_CHARGE_LIMIT, buf, sizeof(buf)) < 0) return -1;
        printf("%s%%\n", buf);
        return 0;
    }

    long limit;
    if (parse_int(arg, &limit) < 0) {
        fprintf(stderr, "Invalid charge limit '%s': not a number\n", arg);
        return -1;
    }
    if (limit < CHARGE_LIMIT_MIN || limit > CHARGE_LIMIT_MAX) {
        fprintf(stderr, "Charge limit must be %d-%d\n", CHARGE_LIMIT_MIN, CHARGE_LIMIT_MAX);
        return -1;
    }

    if (sysfs_write_int(NODE_CHARGE_LIMIT, (int)limit) < 0) return -1;
    printf("Charge limit set to %ld%% (set charge-mode to custom to take effect)\n", limit);
    return 0;
}

static int cmd_battery_cycle(void) {
    char buf[SYSFS_BUF_SIZE];
    if (sysfs_read(NODE_BATTERY_CYCLE, buf, sizeof(buf)) < 0) return -1;
    printf("%s\n", buf);
    return 0;
}

static int cmd_gpu_boost(const char *arg) {
    if (!arg) {
        int val;
        if (sysfs_read_int(NODE_GPU_BOOST, &val) < 0) return -1;
        printf("%s\n", val ? "on" : "off");
        return 0;
    }

    int val = -1;
    if (strcmp(arg, "on")  == 0 || strcmp(arg, "1") == 0) val = 1;
    if (strcmp(arg, "off") == 0 || strcmp(arg, "0") == 0) val = 0;
    if (val < 0) {
        fprintf(stderr, "Invalid value '%s'. Use: on/off or 1/0\n", arg);
        return -1;
    }

    if (sysfs_write_int(NODE_GPU_BOOST, val) < 0) return -1;
    printf("GPU boost %s\n", val ? "enabled" : "disabled");
    return 0;
}

/* ── usage ───────────────────────────────────────────────────────────────── */

static void usage(void) {
    fprintf(stderr,
        "Usage: aorus-ctl <command> [value]\n"
        "\n"
        "Commands:\n"
        "  status                      Show all current settings\n"
        "\n"
        "  fan-mode [mode]             Get/set fan mode\n"
        "                              Modes: normal(0) silent(1) gaming(2)\n"
        "                                     custom(3) auto(4) fixed(5)\n"
        "\n"
        "  fan-speed [speed]           Get/set custom fan speed (%d-%d, step %d)\n"
        "                              Requires auto or fixed fan mode\n"
        "\n"
        "  fan-curve dump [file]       Dump all 15 curve points to stdout or file\n"
        "  fan-curve load <file>       Load curve from file\n"
        "  fan-curve [idx [temp spd]]  Get/set single curve point\n"
        "                              idx: %d-%d, temp: %d-%d°C, spd: %d-%d\n"
        "                              Requires custom fan mode\n"
        "\n"
        "  charge-mode [normal|custom] Get/set charging mode\n"
        "  charge-limit [60-100]       Get/set battery charge limit %%\n"
        "                              Requires custom charge mode\n"
        "\n"
        "  battery-cycle               Show battery cycle count (read-only)\n"
        "\n"
        "  gpu-boost [on|off]          Get/set GPU boost\n"
        "\n"
        "Write commands require sudo.\n",
        FAN_SPEED_MIN, FAN_SPEED_MAX, FAN_SPEED_STEP,
        FAN_CURVE_IDX_MIN, FAN_CURVE_IDX_MAX,
        FAN_CURVE_TEMP_MIN, FAN_CURVE_TEMP_MAX,
        FAN_CURVE_SPD_MIN, FAN_CURVE_SPD_MAX
    );
}

/* ── main ────────────────────────────────────────────────────────────────── */

int main(int argc, char *argv[]) {
    if (argc < 2) { usage(); return 1; }

    const char *cmd = argv[1];

    if (strcmp(cmd, "--help") == 0 || strcmp(cmd, "-h") == 0) {
        usage(); return 0;
    }
    if (strcmp(cmd, "status") == 0)
        return cmd_status() < 0 ? 1 : 0;
    if (strcmp(cmd, "fan-mode") == 0)
        return cmd_fan_mode(argc > 2 ? argv[2] : NULL) < 0 ? 1 : 0;
    if (strcmp(cmd, "fan-speed") == 0)
        return cmd_fan_speed(argc > 2 ? argv[2] : NULL) < 0 ? 1 : 0;
    if (strcmp(cmd, "fan-curve") == 0)
        return cmd_fan_curve(
            argc > 2 ? argv[2] : NULL,
            argc > 3 ? argv[3] : NULL,
            argc > 4 ? argv[4] : NULL
        ) < 0 ? 1 : 0;
    if (strcmp(cmd, "charge-mode") == 0)
        return cmd_charge_mode(argc > 2 ? argv[2] : NULL) < 0 ? 1 : 0;
    if (strcmp(cmd, "charge-limit") == 0)
        return cmd_charge_limit(argc > 2 ? argv[2] : NULL) < 0 ? 1 : 0;
    if (strcmp(cmd, "battery-cycle") == 0)
        return cmd_battery_cycle() < 0 ? 1 : 0;
    if (strcmp(cmd, "gpu-boost") == 0)
        return cmd_gpu_boost(argc > 2 ? argv[2] : NULL) < 0 ? 1 : 0;

    fprintf(stderr, "Unknown command '%s'\n\n", cmd);
    usage();
    return 1;
}