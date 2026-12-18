# Nimmt den von PlatformIO geladenen GCC, damit auf dem PC kein Compiler installiert sein muss.
import os

Import("env")

paket = os.path.join(env.subst("$PROJECT_PACKAGES_DIR"), "toolchain-gccmingw32")
if os.path.isdir(paket):
    env.PrependENVPath("PATH", os.path.join(paket, "bin"))
    env.Append(LINKFLAGS=["-static"])
env.Append(CXXFLAGS=["-std=gnu++11"])
