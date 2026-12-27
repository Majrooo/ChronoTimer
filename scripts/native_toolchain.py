# ChronoTimer - PlatformIO extra script for the `native` (host) test environment.
#
# On Windows the native platform needs a GCC on PATH. When the host has none, this
# script prepends the MinGW toolchain pulled in by `platform_packages`
# (platformio/toolchain-gccmingw32) instead of asking the user to install one.
# On Linux/macOS the system compiler is found directly, so nothing is touched.

import os
import shutil

Import("env")


def _ensure_host_compiler(env):
    if shutil.which("gcc") and shutil.which("g++"):
        return  # system compiler is available
    try:
        pkg_dir = env.PioPlatform().get_package_dir("toolchain-gccmingw32")
    except Exception:
        pkg_dir = None
    if pkg_dir:
        env.PrependENVPath("PATH", os.path.join(pkg_dir, "bin"))
        # Link the test binary statically so it runs without the MinGW DLLs on PATH.
        env.Append(LINKFLAGS=["-static"])
        print("ChronoTimer: using bundled MinGW toolchain from", pkg_dir)


_ensure_host_compiler(env)
