#!/usr/bin/env bash
# The compiler installation has a localized banner, which configure cannot recognize.
if [ "$#" = 1 ] && [ "$1" = "-nologo-" ]; then
    echo "Microsoft (R) C/C++ Optimizing Compiler Version 19.44 for x86"
    exit 0
fi
exec cl.exe "$@"
