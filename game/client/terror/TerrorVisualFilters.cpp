// Local visual presets, shared gallery rendering and Character material strength.
// Gameplay rules, HUD and glows keep their existing owners. IDs persist in configs.
#include "cbase.h"

#include "TerrorVisualFilters.h"
#include "view_scene.h"
#include "view_shared.h"
#include "rendertexture.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "ienginevgui.h"
#include "tier1/utlstring.h"
#include "tier0/memdbgon.h"

static ConVar cl_visual_filter(
    "cl_visual_filter", "0", FCVAR_ARCHIVE | FCVAR_SS,
    "Local scene filter: 0=off, 1..33=TLOU-inspired, 34=Mike Klubnika-inspired, 35=The Walking Dead-inspired, 36=TF2-inspired, 37=Minecraft-inspired.",
    true, 0, true, TerrorVisualFilters::Count - 1 );
static ConVar cl_visual_filter_strength( "cl_visual_filter_strength", "1", FCVAR_ARCHIVE | FCVAR_SS,
                                         "Blend strength of the selected local visual filter.", true, 0, true,
                                         1 );

namespace
{
struct VisualFilterPreset
{
	float saturation, contrast, exposure, gamma;
	float red, green, blue, levels;
	float pixels, grain, effect, edges;
};

// Black & White, Dreampop, Old West, then the Part I/II catalog and Dither Punk.
// Original Source adaptations of the references, not extracted game shaders.
const VisualFilterPreset s_Presets[] = {
    { 0, 1.05f, 1, 1, 1, 1, 1, 0, 1, 0, 0, 0 },                         // 1 Black and white
    { 1.2f, .8f, 1.12f, .9f, 1.08f, .94f, 1.12f, 0, 1, .01f, 0, 0 },    // 2 Dreampop
    { .35f, 1.18f, .95f, 1.05f, 1.15f, .96f, .70f, 0, 1, .035f, 0, 0 }, // 3 Old West
    { 1.15f, 1.2f, 1, 1, 1, 1, 1, 6, 1, 0, 1, .75f },                   // 4 Graphic
    { 0, 1.1f, 1, 1, 1, 1, 1, 0, 1, 0, 2, .4f },                        // 5 Headache: red and ivory
    { .4f, 1.15f, .9f, 1, .78f, .9f, 1, 8, 1, .012f, 4, .45f },      // 6 Afterlife: dark illustrated palette
    { 1.3f, 1.1f, 1, 1, 1, 1, 1, 0, 4, 0, 6, 0 },                    // 7 8-bit
    { .8f, .9f, 1.1f, .95f, 1, 1, .96f, 12, 1, .015f, 5, .25f },     // 8 Watercolor
    { .7f, 1.3f, .9f, 1.05f, .82f, .94f, .92f, 9, 1, .01f, 1, .3f }, // 9 Dungeon
    { 0, 1.1f, 1, 1, 1, 1, 1, 0, 1, 0, 7, .65f },                    // 10 Void: pale ink silhouette
    { 1.5f, 1.1f, 1, 1, 1, 1, 1, 4, 1, 0, 8, .8f },                  // 11 Pop poster
    { .6f, 1.1f, 1.05f, .9f, 1.1f, .93f, .83f, 0, 1, .04f, 9, 0 },   // 12 1960
    { 1, 1.15f, 1, 1, 1, 1, 1, 3, 2, 0, 10, .2f },                   // 13 Dither punk
    { .9f, 1.05f, 1, 1, .82f, .96f, 1.18f, 0, 1, 0, 0, 0 },          // 14 Cool
    { .95f, 1.05f, 1, 1, 1.15f, 1, .8f, 0, 1, 0, 0, 0 },             // 15 Warm
    { 1.8f, 1.1f, 1.05f, .95f, 1, 1, 1, 0, 1, 0, 0, 0 },             // 16 Vibrant
    { 0, 1.65f, .9f, 1.15f, 1, 1, 1, 0, 1, .045f, 0, .1f },          // 17 Noir
    { .8f, 1.15f, 1, 1, 1, 1, 1, 0, 1, 0, 11, 0 },                   // 18 Blorange
    { 0, 1.05f, 1, 1, 1.15f, .94f, .66f, 0, 1, .015f, 0, 0 },        // 19 Sepia
    { .5f, .85f, 1, 1, 1.06f, 1, .86f, 0, 1, .045f, 0, 0 },          // 20 Vintage
    { 1.3f, 1.25f, 1, 1, 1, 1, 1, 8, 1, .02f, 12, .3f },             // 21 Beasts
    { 0, 1.35f, .9f, 1, 1, .5f, .3f, 8, 1, .035f, 13, .15f },        // 22 Terminated
    { 1, 1.1f, 1, 1, .8f, 1, 1.05f, 6, 2, 0, 14, .4f },              // 23 Gridlocked
    { 1.4f, 1.2f, 1, 1, .8f, .7f, 1.2f, 0, 1, 0, 15, .5f },          // 24 Blacklight
    { .5f, .7f, 1.15f, .8f, 1.1f, 1, .75f, 0, 1, .025f, 0, 0 },      // 25 Desert fog
    { 0, 1.3f, .9f, 1, 1, .4f, .35f, 0, 1, .02f, 16, .15f },         // 26 Blood
    { 1.1f, 1.45f, 1, 1, 1, .8f, .5f, 6, 1, .02f, 17, .4f },         // 27 Inferno
    { 1.15f, 1.2f, 1.1f, 1, 1, .85f, .6f, 0, 1, .01f, 17, .1f },     // 28 Fire
    { 1, 1.1f, 1, 1, 1, 1, 1, 4, 1, 0, 18, .25f },                   // 29 Trinity
    { 1.3f, 1.15f, .95f, 1, 1.1f, .75f, 1.1f, 0, 1, .035f, 19, 0 },  // 30 Pusher
    { 1, 1.4f, .8f, 1, .7f, 1, 1, 5, 1, .025f, 3, .6f },             // 31 Demons
    { 1.5f, 1.3f, 1, 1, 1, 1, 1, 7, 2, .025f, 20, .4f },             // 32 Drugzone
    { .25f, 1.2f, .7f, 1.1f, .65f, .8f, 1.2f, 0, 1, .02f, 0, 0 },    // 33 Moonlight
    { .45f, 1.12f, 1.05f, .9f, .91f, .98f, .92f, 24, 2, .025f, 21, .12f }, // 34 Mike Klubnika
    { .82f, 1.0f, 1.02f, .96f, 1, 1, 1, 0, 1, 0, 22, .62f }, // 35 The Walking Dead: painted color and ink
    { 1.12f, 1, 1.04f, .98f, 1, 1, 1, 0, 1, 0, 23, 0 }, // 36 TF2: broad color, cool shadows, warm light, no ink
    { 1.08f, 1, 1.03f, 1, 1, 1, 1, 0, 1, 0, 24, 0 } // 37 Minecraft: crisp pixels, vivid pigment, no ink
};
COMPILE_TIME_ASSERT( ARRAYSIZE( s_Presets ) + 1 == TerrorVisualFilters::Count );

int s_CaptureSlot = 0;
struct PreviewCapture
{
	bool valid = false;
	int slot = -1;
	Rect_t rect = { 0, 0, 0, 0 };
	CUtlString level;
};
// A capture already contains its material lighting. Never reuse a comic/TF2
// character frame for Off, another style, or the neutral fallback.
PreviewCapture s_PreviewCaptures[3];
const char *s_PreviewTargets[] = {
    "_rt_TerrorFilterPreview", "_rt_TerrorComicPreview", "_rt_TerrorTF2Preview"
};
COMPILE_TIME_ASSERT( ARRAYSIZE( s_PreviewCaptures ) == ARRAYSIZE( s_PreviewTargets ) );
CMaterialReference s_PreviewMaterial;

int PreviewLayerForFilter( int id )
{
	return id == TerrorVisualFilters::WalkingDead ? 1 : id == TerrorVisualFilters::TF2 ? 2 : 0;
}

bool IsCapturedPreviewCurrent( const PreviewCapture &capture )
{
	return capture.valid && capture.slot == s_CaptureSlot && engine->IsInGame() &&
	       !Q_stricmp( capture.level.String(), engine->GetLevelName() );
}

void CapturePreview( const CViewSetup *view )
{
	if ( GET_ACTIVE_SPLITSCREEN_SLOT() != s_CaptureSlot || !enginevgui || enginevgui->IsGameUIVisible() ||
	     engine->Con_IsVisible() || engine->IsLevelMainMenuBackground() )
		return;
	SplitScreenConVarRef selection( "cl_visual_filter" ), strength( "cl_visual_filter_strength" );
	// A material-pixelated capture is not a neutral source for other cards.
	if ( selection.GetInt( s_CaptureSlot ) == TerrorVisualFilters::Minecraft )
		return;
	// Capture only periodically; the gallery needs a still frame, not a video.
    static double nextCapture = 0.0;
    const double now = Plat_FloatTime();
    if ( now < nextCapture ) return;
    nextCapture = now + 0.25;
    const int layer = strength.GetFloat( s_CaptureSlot ) > 0
	    ? PreviewLayerForFilter( selection.GetInt( s_CaptureSlot ) ) : 0;
	ITexture *texture = materials->FindTexture( s_PreviewTargets[layer], TEXTURE_GROUP_RENDER_TARGET, false );
	if ( !texture || texture->IsError() )
		return;
	PreviewCapture &capture = s_PreviewCaptures[layer];
	const int width = texture->GetActualWidth();
	const int height =
	    clamp( int( width * float( view->height ) / view->width ), 1, texture->GetActualHeight() );
	Rect_t source = { view->x, view->y, view->width, view->height };
	capture.rect.x = capture.rect.y = 0;
	capture.rect.width = width;
	capture.rect.height = height;
	CMatRenderContextPtr context( materials );
	// GPU copy stays before the screen filter, glows, HUD and GameUI.
	context->CopyRenderTargetToTextureEx( texture, 0, &source, &capture.rect );
	capture.slot = s_CaptureSlot;
	capture.level = engine->GetLevelName();
	capture.valid = true;
}

void SetFilterConstant( IMaterial *material, int index, const float values[4] )
{
	static const char *axes[] = { "x", "y", "z", "w" };
	for ( int axis = 0; axis < 4; ++axis )
	{
		char name[16];
		Q_snprintf( name, sizeof( name ), "$c%d_%s", index, axes[axis] );
		material->FindVar( name, NULL )->SetFloatValue( values[axis] );
	}
}

bool DrawFilter( int id, ITexture *scene, const Rect_t &rect, int x, int y, int destinationWidth,
                 int destinationHeight, float blend, bool preview )
{
	if ( !scene || scene->IsError() || rect.width <= 0 || rect.height <= 0 || id < 0 ||
	     id >= TerrorVisualFilters::Count )
		return false;
	static CMaterialReference material;
	CMaterialReference &reference = preview ? s_PreviewMaterial : material;
	if ( !reference.IsValid() )
		reference.Init( preview ? "effects/terror_visual_filter_preview" : "effects/terror_visual_filter",
		                TEXTURE_GROUP_CLIENT_EFFECTS );
	if ( !reference.IsValid() || reference->IsErrorMaterial() )
		return false;
	const VisualFilterPreset neutral = { 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 0, 0 };
	const VisualFilterPreset &preset = id ? s_Presets[id - 1] : neutral;
	const float width = float( scene->GetActualWidth() ), height = float( scene->GetActualHeight() );
	if ( width <= 0 || height <= 0 )
		return false;
	reference->FindVar( "$basetexture", NULL )->SetTextureValue( scene );
	const float screen[4] = { 1.0f / width, 1.0f / height, gpGlobals->curtime, id ? blend : 0 };
	const float viewport[4] = { rect.x / width, rect.y / height, rect.width / width, rect.height / height };
	const float color[4] = { preset.saturation, preset.contrast, preset.exposure, preset.gamma };
	const float palette[4] = { preset.red, preset.green, preset.blue, preset.levels };
	// A reference-height grid gives the same appearance at 720p, 1080p and 4K.
	const float pixels =
	    preset.pixels > 1 ? MAX( 1.0f, floorf( preset.pixels * rect.height / 540.0f + .5f ) ) : 1;
	const float surface[4] = { pixels, preset.grain, preset.effect, preset.edges };
	SetFilterConstant( reference, 0, screen );
	SetFilterConstant( reference, 1, viewport );
	SetFilterConstant( reference, 2, color );
	SetFilterConstant( reference, 3, palette );
	SetFilterConstant( reference, 4, surface );
	CMatRenderContextPtr context( materials );
	context->DrawScreenSpaceRectangle( reference, x, y, destinationWidth, destinationHeight, rect.x, rect.y,
	                                   rect.x + rect.width - 1, rect.y + rect.height - 1, int( width ),
	                                   int( height ) );
	return true;
}
}

float TerrorVisualFilters::GetCharacterStrength()
{
	static SplitScreenConVarRef selection( "cl_visual_filter" ), strength( "cl_visual_filter_strength" );
	const int slot = GET_ACTIVE_SPLITSCREEN_SLOT();
	return selection.GetInt( slot ) == WalkingDead ? clamp( strength.GetFloat( slot ), 0.0f, 1.0f ) : 0.0f;
}

float TerrorVisualFilters::GetTF2Strength()
{
	static SplitScreenConVarRef selection( "cl_visual_filter" ), strength( "cl_visual_filter_strength" );
	const int slot = GET_ACTIVE_SPLITSCREEN_SLOT();
	return selection.GetInt( slot ) == TF2 ? clamp( strength.GetFloat( slot ), 0.0f, 1.0f ) : 0.0f;
}

void TerrorVisualFilters::RequestPreview( int slot )
{
	// Freeze the most recent clean gameplay frame when opening the gallery.
	// A missing scene uses the bundled demo; never capture an open menu.
	s_CaptureSlot = slot;
}

void TerrorVisualFilters::ReleasePreview()
{
	if ( s_PreviewMaterial.IsValid() )
		s_PreviewMaterial.Shutdown();
}

bool TerrorVisualFilters::HasCapturedPreview()
{
	return IsCapturedPreviewCurrent( s_PreviewCaptures[0] ) ||
	       IsCapturedPreviewCurrent( s_PreviewCaptures[1] ) ||
	       IsCapturedPreviewCurrent( s_PreviewCaptures[2] );
}

bool TerrorVisualFilters::DrawPreview( int id, int x, int y, int width, int height )
{
	const int requestedLayer = PreviewLayerForFilter( id );
	const int layer = IsCapturedPreviewCurrent( s_PreviewCaptures[requestedLayer] ) ? requestedLayer : 0;
	const PreviewCapture &capture = s_PreviewCaptures[layer];
	const bool captured = IsCapturedPreviewCurrent( capture );
	ITexture *texture =
	    materials->FindTexture( captured ? s_PreviewTargets[layer] : "vgui/maps/c2m5_concert",
	                            captured ? TEXTURE_GROUP_RENDER_TARGET : TEXTURE_GROUP_VGUI, false );
	if ( !texture || texture->IsError() )
		return false;
	Rect_t rect = captured ? capture.rect : Rect_t();
	if ( !captured )
	{
		rect.x = rect.y = 0;
		rect.width = texture->GetActualWidth();
		rect.height = texture->GetActualHeight();
	}
	// Letterbox the source instead of stretching it into the card.
	const float scale = MIN( float( width ) / rect.width, float( height ) / rect.height );
	const int w = int( rect.width * scale ), h = int( rect.height * scale );
	CMatRenderContextPtr context( materials );
	int vx, vy, vw, vh;
	context->GetViewport( vx, vy, vw, vh );
	return DrawFilter( id, texture, rect, x - vx + ( width - w ) / 2, y - vy + ( height - h ) / 2, w, h, 1,
	                   true );
}

void TerrorVisualFilters::Render( const CViewSetup *view )
{
	if ( !view || !engine->IsInGame() || view->width <= 0 || view->height <= 0 )
		return;
	CapturePreview( view );
	SplitScreenConVarRef selection( "cl_visual_filter" ), strength( "cl_visual_filter_strength" );
	const int id = selection.GetInt( GET_ACTIVE_SPLITSCREEN_SLOT() );
	const float blend = strength.GetFloat( GET_ACTIVE_SPLITSCREEN_SLOT() );
	if ( id <= 0 || id > ARRAYSIZE( s_Presets ) || blend <= 0 )
		return;

	Rect_t rect;
	UpdateScreenEffectTexture( 0, view->x, view->y, view->width, view->height, false, &rect );
	ITexture *scene = GetFullFrameFrameBufferTexture( 0 );
	DrawFilter( id, scene, rect, 0, 0, view->width, view->height, blend, false );
}

class CTerrorVisualFilterPreview : public ITerrorVisualFilterPreview
{
public:
	bool Draw( int id, int x, int y, int width, int height ) OVERRIDE
	{
		return TerrorVisualFilters::DrawPreview( id, x, y, width, height );
	}
};

EXPOSE_SINGLE_INTERFACE( CTerrorVisualFilterPreview, ITerrorVisualFilterPreview,
                         TERROR_VISUAL_FILTER_PREVIEW_INTERFACE_VERSION );
