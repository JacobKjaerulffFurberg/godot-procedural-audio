#!/usr/bin/env python
import os

from SCons.Script import ARGUMENTS

# Trim godot-cpp's generated bindings to only the engine classes this extension
# uses (see build_profile.json). Without this, godot-cpp compiles ~1500 classes
# (~8 min); with it, a couple dozen. Injected into ARGUMENTS so it applies to
# every invocation (local + CI) without changing the command line. Can still be
# overridden on the command line: `scons build_profile=`.
_profile = os.path.abspath("build_profile.json")
if os.path.exists(_profile):
    ARGUMENTS.setdefault("build_profile", _profile)

# Pull in godot-cpp's build environment (handles platform, arch, MSVC detection, etc.)
env = SConscript("godot-cpp/SConstruct")

# Our source tree.
env.Append(CPPPATH=["src/"])
sources = Glob("src/*.cpp")

# Compile the class-reference XML (doc_classes/) into the editor/debug library so
# the extension's methods show up in Godot's built-in F1 help.
if env["target"] in ["editor", "template_debug"]:
    try:
        doc_data = env.GodotCPPDocData("src/gen/doc_data.gen.cpp", source=Glob("doc_classes/*.xml"))
        sources.append(doc_data)
    except AttributeError:
        print("Skipping class-reference docs (godot-cpp lacks doc support).")

libname = "libsynth"
bindir = "addons/procedural_audio/bin"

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
