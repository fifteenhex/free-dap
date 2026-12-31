# SPDX-License-Identifier: BSD-3-Clause
#
# Free-DAP on a WeAct CH32X035 core board, built with ch32fun:
#
#     meson setup build --cross-file cross/ch32x035.ini
#     ninja -C build
#     ninja -C build flash

project('free-dap-ch32x035', 'c',
  meson_version: '>= 1.3',
  default_options: ['c_std=gnu11', 'warning_level=1', 'buildtype=minsize', 'b_lto=true'],
)

if get_option('vref_min_mv') > 0 and get_option('vref_min_mv') < 100
  error('vref_min_mv is 0 for no check, or at least 100: it lets go 100 mV below it')
endif
if get_option('vref_min_mv') > 3300 * get_option('vref_divider')
  error('vref_min_mv @0@ is more than PA0 can see through a divider by @1@'.format(
    get_option('vref_min_mv'), get_option('vref_divider')))
endif

if not meson.is_cross_build()
  error('This is firmware, configure with --cross-file cross/ch32x035.ini')
endif

cc = meson.get_compiler('c')

# Debian's picolibc puts its headers on the compiler's default path,
# Ubuntu's does not: fall back to newlib's, from libnewlib-dev.
if not cc.has_header('string.h')
  newlib = '/usr/include/newlib'
  if not cc.has_header('string.h', args: ['-isystem', newlib])
    error('no C library headers: install picolibc-riscv64-unknown-elf or libnewlib-dev')
  endif
  add_project_arguments('-isystem', newlib, language: 'c')
endif
objcopy = find_program('objcopy')

# ch32fun is the submodule in subprojects/
ch32fun = subproject('ch32fun')

# What ch32fun.mk would have passed for TARGET_MCU:=CH32X035
add_project_arguments(
  '-DCH32X03x=1',
  '-ffunction-sections',
  '-fdata-sections',
  '-fmessage-length=0',
  '-msmall-data-limit=8',
  '-fno-tree-loop-distribute-patterns',
  '-Werror=implicit-function-declaration',
  '-DVREF_MIN_MV=@0@'.format(get_option('vref_min_mv')),
  '-DVREF_DIVIDER=@0@'.format(get_option('vref_divider')),
  '-DCLOCK_TEST=@0@'.format(get_option('clock_test')),
  language: 'c',
)

add_project_link_arguments(
  '-Wl,--gc-sections',
  '-Wl,--print-memory-usage',
  '-Wl,--no-warn-rwx-segments',    # the bit loops run from RAM, see dap_config.h
  '-lgcc',
  language: 'c',
)

ldscript = custom_target('ch32x035.ld',
  input: ch32fun.get_variable('ch32fun_ld'),
  output: 'ch32x035.ld',
  command: [files('tools/ldscript.sh'), '@OUTPUT@', '@INPUT@', cc.cmd_array()],
)

# The Free-DAP core is two directories up, shared by every platform
elf = executable('free_dap_ch32x035.elf',
  'main.c', 'vref.c', '../../dap.c',
  ch32fun.get_variable('fsusb_src'),
  include_directories: include_directories('.', '../..'),
  dependencies: ch32fun.get_variable('ch32fun_dep'),
  link_args: ['-T', ldscript.full_path()],
  link_depends: ldscript,
)

bin = custom_target('free_dap_ch32x035.bin',
  input: elf,
  output: 'free_dap_ch32x035.bin',
  command: [objcopy, '-O', 'binary', '@INPUT@', '@OUTPUT@'],
  build_by_default: true,
)

if get_option('minichlink') != ''
  minichlink = find_program(get_option('minichlink'), native: true)
else
  minichlink = ch32fun.get_variable('minichlink')
endif
if minichlink.found()
  run_target('flash', command: [minichlink, '-w', bin, 'flash', '-b'])
endif
