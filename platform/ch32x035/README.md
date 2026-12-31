# Free-DAP on a WeAct CH32X035 core board

A CMSIS-DAP v2 probe (SWD and JTAG, bulk endpoints) on the WeAct Studio
CH32X035F8U6 board, built with [ch32fun](https://github.com/cnlohr/ch32fun).
`subprojects/ch32fun` is a submodule of a ch32fun fork, next to this repo
wherever it is cloned from: the port needs its meson build and its fsusb
fixes, which upstream ch32fun does not have yet.

## Wiring

| Pin | Function |
|:---:|:---|
| PA0 | VREF sense, the target's I/O supply |
| PA1 | nRESET, open drain (pulled low or let go) |
| PA4 | SWDIO / TMS |
| PA5 | SWCLK / TCK |
| PA6 | TDO |
| PA7 | TDI |
| GND | GND |
| PB12 (LED) | off: no VREF; on: VREF; flickering: requests |

PA2 and PA3 are left free for a serial port later.

The pins are 3.3 V, and not 5 V tolerant. A target at another voltage
needs a level shifter with its target side on VREF. The CH32X035's outputs
are push-pull only, so nRESET's open drain is done by switching the pin
between driving low and being an input.

## VREF

The probe only drives its pins while the target's VREF, read on PA0
through the ADC, is at least `vref_min_mv` (3000 mV by default, right for
pins wired straight to a 3.3 V target). Below that a connect is refused,
and pins already driven are let go, so a target without power is never
fed through them. Once driving, it lets go only 100 mV below the
threshold, so a target right at it does not flap. VREF is looked at every
millisecond, and while the pins are let go, transfers fail as they would
with a target that does not answer.

Wire PA0 to the target's supply, and fit a pull-down (100k) on PA0 so
that an unplugged target reads 0 V rather than whatever a floating input
likes. A divider ahead of PA0 should be 10k or less: the ADC samples
briefly, and a higher one reads low (which errs on the safe side). The
reading assumes the board's own supply is 3.3 V.

| Option | Default | |
|---|---|---|
| `-Dvref_min_mv=N` | 3000 | lowest VREF to drive at, in mV, at least 100; 0 turns the check off |
| `-Dvref_divider=N` | 1 | VREF comes to PA0 through a divider by N, for targets above 3.3 V behind a shifter |

The voltage can be read with vendor command 0x80, which answers 0x80, a
status and the millivolts, little endian. From OpenOCD:

    cmsis-dap cmd 0x80

## Building and flashing

    git submodule update --init
    meson setup build --cross-file cross/ch32x035.ini
    ninja -C build
    ninja -C build flash

It needs a RISC-V GCC (`gcc-riscv64-unknown-elf`) and its C library
headers (`picolibc-riscv64-unknown-elf` or `libnewlib-dev`). The flash
target runs minichlink, which the ch32fun subproject builds when libusb is
installed, or another one given with `-Dminichlink=`. It flashes through a
WCH-LinkE, or through the chip's USB bootloader: hold BOOT while plugging
the board in.

GitHub Actions builds it, as is and in the two variants below, on every
change to the port or the core (`.github/workflows/ch32x035.yml`).

## Using it

On Linux the probe needs a udev rule for access without root:

    SUBSYSTEM=="usb", ATTRS{idVendor}=="1209", ATTRS{idProduct}=="0003", MODE="0660", TAG+="uaccess"

1209:0003 is a pid.codes test ID: fine on the bench, not for anything that
leaves it. OpenOCD, pyOCD and probe-rs find it by the "CMSIS-DAP" in its
interface string, for example

    openocd -f interface/cmsis-dap.cfg -c "cmsis-dap backend usb_bulk" \
        -c "adapter speed 1000" -f target/stm32f1x.cfg

There is no CMSIS-DAP v1 (HID) interface and no Windows (WinUSB)
descriptor yet.

## Clock calibration

`DAP_CONFIG_DELAY_CONSTANT` and `DAP_CONFIG_FAST_CLOCK` in `dap_config.h`
are estimates. To measure them, build with `-Dclock_test=N`: the firmware
then only runs `dap_clock_test(N)`, a clock on SWCLK (PA5), whatever VREF
says, so leave the target off it. The constant is the N that gives 1 kHz,
and the fast clock threshold is the frequency with N = 1. Build with
`-Dclock_test=-1` for the probe again.
