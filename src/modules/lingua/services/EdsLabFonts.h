#pragma once

#include <builtinFonts/edslab.h>

class GfxRenderer;

// Register the built-in EdsLab reader sizes and the 8 pt annotation face.
void insertEdsLabFonts(GfxRenderer& renderer);

// main.cpp builds the UI families from upstream's Ubuntu data; with these it gets the EdsLab UI faces
// instead (upstream's 10 pt slot holds an 11 pt EdsLab for legibility), and Ubuntu is not linked.
#if CROSSLINGUA_UI_EDSLAB
#define ubuntu_8_regular edslab_ui_8_regular
#define ubuntu_10_regular edslab_ui_10_regular
#define ubuntu_10_bold edslab_ui_10_bold
#define ubuntu_12_regular edslab_ui_12_regular
#define ubuntu_12_bold edslab_ui_12_bold
#endif
