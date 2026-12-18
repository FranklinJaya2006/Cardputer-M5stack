import os

Import("env")

SKIP_FILES = {
    "AudioOutputI2S.cpp",
    "AudioOutputI2SNoDAC.cpp",
    "AudioOutputSPDIF.cpp",
}


def skip_legacy_i2s(node):
    if os.path.basename(node.get_path()) in SKIP_FILES:
        return None
    return node


env.AddBuildMiddleware(skip_legacy_i2s)
# GCC 14 (ESP-IDF 5.3+) treats -Wincompatible-pointer-types as an error in legacy C libs (e.g. libmad)
env.Append(CFLAGS=["-Wno-incompatible-pointer-types"])
