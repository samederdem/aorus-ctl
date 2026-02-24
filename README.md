# aorus-ctl

CLI tool for controlling the Gigabyte Aorus laptop embedded controller on Linux.

Wraps the sysfs interface exposed by the [aorus_laptop kernel module](https://github.com/tangalbert919/gigabyte-laptop-wmi).

## Requirements

The `aorus_laptop` kernel module must be installed and loaded:

```bash
lsmod | grep aorus_laptop
```

If it's not loaded, follow the [installation instructions](https://github.com/tangalbert919/gigabyte-laptop-wmi/blob/master/INSTALL.md).

## Build

```bash
make
```

## Install

```bash
make install          # installs to /usr/local/bin
make install PREFIX=~/.local
```

Write commands require `sudo` as they write to sysfs nodes owned by root.

## Usage

```bash
aorus-ctl <command> [value]
```

### status

Show all current settings:

```bash
aorus-ctl status
```

### Fan mode

Get or set the fan mode:

```bash
aorus-ctl fan-mode          # get current mode
sudo aorus-ctl fan-mode gaming
sudo aorus-ctl fan-mode silent
sudo aorus-ctl fan-mode auto
```

| Mode | ID |
|------|----|
| normal | 0 |
| silent | 1 |
| gaming | 2 |
| custom | 3 |
| auto   | 4 |
| fixed  | 5 |

### Fan speed

Set the custom fan speed cap (used in `auto` mode):

```bash
aorus-ctl fan-speed         # get current speed
sudo aorus-ctl fan-speed 75 # set to 75% (25-100, steps of 5)
```

Requires `auto` or `fixed` fan mode to take effect.

### Fan curve

The fan curve consists of 15 points (index 0–14), each mapping a temperature to a fan speed. Requires `custom` fan mode.

```bash
# Dump entire curve to stdout
aorus-ctl fan-curve dump

# Save curve to a file
aorus-ctl fan-curve dump my-curve.txt

# Load a curve from a file
sudo aorus-ctl fan-curve load my-curve.txt

# Read a single point
aorus-ctl fan-curve 3

# Set a single point (index temp speed)
sudo aorus-ctl fan-curve 3 65 180
```

**File format:**

```
# Aorus fan curve
# index  temp(C)  speed(0-255)
0 30 60
1 40 80
2 50 120
3 60 160
4 70 200
5 80 240
6 90 255
```

Lines starting with `#` and blank lines are ignored. You can keep multiple profiles and switch between them:

```bash
sudo aorus-ctl fan-curve load profiles/silent.txt
sudo aorus-ctl fan-curve load profiles/gaming.txt
```

### Battery charge limit

Limit the battery charge level to extend battery lifespan:

```bash
aorus-ctl charge-mode           # get current mode
aorus-ctl charge-limit          # get current limit

sudo aorus-ctl charge-mode custom
sudo aorus-ctl charge-limit 80  # stop charging at 80% (60-100)
```

`charge-mode` must be set to `custom` for the limit to take effect. Set it back to `normal` to charge to 100%.

### Battery cycle count

```bash
aorus-ctl battery-cycle   # read-only
```

### GPU boost

Enable NVIDIA Dynamic Boost (RTX series only):

```bash
aorus-ctl gpu-boost         # get current state
sudo aorus-ctl gpu-boost on
sudo aorus-ctl gpu-boost off
```

## Compatibility

Should work on any model supported by the `aorus_laptop` kernel module — see the [upstream compatibility list](https://github.com/tangalbert919/gigabyte-laptop-wmi#model-support).