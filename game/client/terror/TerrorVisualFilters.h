#ifndef TERROR_VISUAL_FILTERS_H
#define TERROR_VISUAL_FILTERS_H
#pragma once

// Local selection shared by Character materials, scene pass and filter gallery.
// Preview keeps each material style separate and never captures an open menu.
class CViewSetup;

#define TERROR_VISUAL_FILTER_PREVIEW_INTERFACE_VERSION "TerrorVisualFilterPreview001"

class ITerrorVisualFilterPreview
{
public:
	virtual bool Draw( int id, int x, int y, int width, int height ) = 0;
};

namespace TerrorVisualFilters
{
enum
{
	WalkingDead = 35,
	TF2 = 36,
	Minecraft = 37,
	Count = 38
};
// Material styles are local to the viewing slot, independent of gameplay rules.
float GetCharacterStrength();
float GetTF2Strength();
void Render( const CViewSetup *view );
void RequestPreview( int slot );
void ReleasePreview();
bool HasCapturedPreview();
bool DrawPreview( int id, int x, int y, int width, int height );
}
#endif
