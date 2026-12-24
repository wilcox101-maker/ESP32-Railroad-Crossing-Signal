# PlatformIO extra script for the release build: keeps this computer's folder names out of the
# binary. Source file names compiled into error messages (__FILE__) would otherwise carry the
# home folder, and with it the user name of whoever built the release.
import os
Import("env")  # noqa: F821  (provided by PlatformIO)

home = os.path.expanduser("~").replace("\\", "/")
proj = env.subst("$PROJECT_DIR").replace("\\", "/")
flags = []
for path, name in ((proj, "crossing"), (home, "~")):
    for p in {path, path[0].lower() + path[1:], path[0].upper() + path[1:], path.replace("/", "\\")}:
        flags += ["-fmacro-prefix-map=%s=%s" % (p, name), "-ffile-prefix-map=%s=%s" % (p, name)]
env.Append(CCFLAGS=flags)
