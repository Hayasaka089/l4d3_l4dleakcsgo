#ifndef TERROR_CROSSHAIR_GEOMETRY_H
#define TERROR_CROSSHAIR_GEOMETRY_H

#include "tier0/basetypes.h"
#include "tier1/utlvector.h"

struct CrossHairRect_t : public Rect_t
{
public:
	void Init( int x1, int y1, int x2, int y2 )
	{
		x = x1;
		y = y1;
		width = x2 - x1;
		height = y2 - y1;
	}
};

//--------------------------------------------------------------------------------------------------------
// Shared with the menu preview; keep the L4D2 gun's original geometry.
inline void BuildTerrorCrosshairRects( int centerX, int centerY, int screenWidth,
    float radius, int crosshairThickness, bool dynamic, bool bCenterDot,
    CUtlVector< CrossHairRect_t > &vecRects, int &gap )
{
	// show crosshair

	int crosshairSize = screenWidth / 128;
	gap = crosshairSize/2;
	if ( dynamic )
	{
		const float gapScale = 0.4f;
		const float lineScale = 0.1f;
		gap = radius * gapScale;
		gap = MAX( 2, gap );

		float dynamicCrosshairSize = 2.0f * radius * lineScale;
		crosshairSize = MAX( crosshairSize, dynamicCrosshairSize );
		crosshairSize = MAX(crosshairSize, gap*2);

		float linePercent = crosshairSize / (float)screenWidth;
		linePercent = MIN( 0.0125f, linePercent );
		crosshairSize = screenWidth * linePercent;
	}


	int crosshairThicknessOffset = crosshairThickness * 0.5f;
	

	CrossHairRect_t r;
	r.Init( centerX - gap - crosshairSize, centerY - crosshairThicknessOffset, centerX - gap, centerY + crosshairThickness - crosshairThicknessOffset );
	vecRects.AddToTail( r );
	r.Init( centerX + gap, centerY - crosshairThicknessOffset, centerX + gap + crosshairSize, centerY + crosshairThickness - crosshairThicknessOffset );
	vecRects.AddToTail( r );
	// top bar
	r.Init( centerX - crosshairThicknessOffset, centerY - gap - crosshairSize, centerX + crosshairThickness - crosshairThicknessOffset, centerY - gap);
	vecRects.AddToTail( r );
	// bottom bar
	r.Init( centerX - crosshairThicknessOffset, centerY + gap, centerX + crosshairThickness - crosshairThicknessOffset, centerY + gap + crosshairSize );
	vecRects.AddToTail( r );
	// center dot
	if ( bCenterDot )
	{
		r.Init( centerX - crosshairThicknessOffset, centerY - crosshairThicknessOffset, centerX + crosshairThickness - crosshairThicknessOffset, centerY + crosshairThickness - crosshairThicknessOffset );
		vecRects.AddToTail( r );
	}

}

#endif
