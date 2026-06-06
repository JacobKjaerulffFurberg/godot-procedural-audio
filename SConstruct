#!/usr/bin/env python
import os

# Pull in godot-cpp's build environment (handles platform, arch, MSVC detection, etc.)
env = SConscript("godot-cpp/SConstruct")

# Our source tree.
env.Append(CPPPATH=["src/"])
sources = Glob("src/*.cpp")

libname = "libsynth"
bindir = "bin"

# godot-cpp exposes env["suffix"] like ".windows.template_debug.x86_64"
# and env["SHLIBSUFFIX"] like ".dll" / ".so" / ".dylib".
if env["platform"] == "macos":
    target = "{0}/{1}.{2}.{3}.framework/{1}.{2}.{3}".format(
        bindir, libname, env["platform"], env["target"]
    )
elif env["platform"] == "ios":
    if env["ios_simulator"]:
        target = "{0}/{1}.{2}.{3}.simulator.a".format(bindir, libname, env["platform"], env["target"])
    else:
        target = "{0}/{1}.{2}.{3}.a".format(bindir, libname, env["platform"], env["target"])
else:
    target = "{0}/{1}{2}{3}".format(bindir, libname, env["suffix"], env["SHLIBSUFFIX"])

library = env.SharedLibrary(target, source=sources)

Default(library)
