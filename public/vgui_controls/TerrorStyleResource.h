// Style resolution is owned by the client-side UiStyleManager. This public
// declaration remains here because existing VGUI resource readers include it.
#pragma once
#include "filesystem.h"

bool ResolveTerrorStyleResource( IFileSystem *fs, const char *file, const char *pathID,
                                 char *out, int outSize );
