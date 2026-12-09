#ifndef _INCLUDED_ASW_BUILD_MAP_FRAME_H
#define _INCLUDED_ASW_BUILD_MAP_FRAME_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/frame.h>

namespace vgui
{
	class Button;
	class ProgressBar;
};
class CASW_Map_Builder;

class CASW_Build_Map_Frame : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CASW_Build_Map_Frame, vgui::Frame );
public:
	CASW_Build_Map_Frame( vgui::Panel *pParent, const char *pElementName );
	virtual ~CASW_Build_Map_Frame();

	virtual void PerformLayout();
	virtual void OnThink();

	CASW_Map_Builder* GetMapBuilder() { return m_pMapBuilder; }

private:
	void UpdateProgress();

	vgui::Label *m_pStatusLabel;
	vgui::ProgressBar *m_pProgressBar;
	float m_fCloseWindowTime;
	bool m_bRunMapAfterBuild;
	CASW_Map_Builder *m_pMapBuilder;
};

#endif // _INCLUDED_ASW_BUILD_MAP_FRAME_H