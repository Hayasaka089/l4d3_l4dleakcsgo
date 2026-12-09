#include "cbase.h"
#include "asw_input.h"
#include "vgui/asw_vgui_ingame_panel.h"
#include "kbutton.h"
#include "cdll_int.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_controls;		// asw: whether to use swarm mouse controls or not

//-----------------------------------------------------------------------------
// Purpose: make sure cursor isn't reset to 0 by the accumulation
//-----------------------------------------------------------------------------
void CASWInput::ActivateMouse (void)
{
	if ( m_fMouseInitialized )
	{
		// asw store mouse pos
		int current_posx, current_posy;
		GetMousePos(current_posx, current_posy);

		CInput::ActivateMouse();

		// asw - move it back to original position
		SetMousePos(current_posx, current_posy);
	}
}

//-----------------------------------------------------------------------------
// Purpose: Don't allow recentering the mouse
//-----------------------------------------------------------------------------
void CASWInput::ResetMouse( void )
{
	int x, y;
	HACK_GETLOCALPLAYER_GUARD( "Mouse behavior is tied to a specific player's status - splitscreen player would depend on which player (if any) is using mouse control" );
	if (MarineControllingTurret() || !asw_controls.GetBool())
	{
		GetWindowCenter( x,  y );
		SetMousePos( x, y );
	}
	else
	{		
		GetMousePos( x, y );	// asw instead of GetWindowCenter, so mouse doesn't move
		SetMousePos( x, y );
	}
}

//-----------------------------------------------------------------------------
// Purpose: AccumulateMouse - asw: stop mouse from being moved back to the centre of the screen
//-----------------------------------------------------------------------------
void CASWInput::AccumulateMouse( void )
{
	// asw store mouse pos
	int current_posx, current_posy;
	GetMousePos(current_posx, current_posy);

	CInput::AccumulateMouse();

	// asw - move it back to original position
	SetMousePos(current_posx, current_posy);
}

//-----------------------------------------------------------------------------
// Purpose: ApplyMouse -- applies mouse deltas to CUserCmd
// Input  : viewangles - 
//			*cmd - 
//			mouse_x - 
//			mouse_y - 
//-----------------------------------------------------------------------------
void CASWInput::ApplyMouse( QAngle& viewangles, CUserCmd *cmd, float mouse_x, float mouse_y )
{
	int current_posx, current_posy;	
	GetMousePos(current_posx, current_posy);

	// JOYPAD REMOVED
	/*
	if (engine->ASW_IsJoypadMode())
	{			
		{
			TurnTowardJoypad(viewangles);
		}
	}
	else
		*/
	{						
		// asw
		if (asw_controls.GetBool() && !MarineControllingTurret())
		{
			TurnTowardMouse(viewangles);

			// Re-center the mouse.

			// force the mouse to the center, so there's room to move
			ResetMouse();
			SetMousePos(current_posx, current_posy);	// asw - swarm wants it unmoved (have to reset to stop buttons locking)
		}
		else
		{
			if (MarineControllingTurret())
			{					
				// accelerate up the mouse intertia
				static float mouse_x_accumulated = 0;
				static float mouse_y_accumulated = 0;

				// decay it
				mouse_x_accumulated *= 0.95f;
				mouse_y_accumulated *= 0.95f;

				mouse_x_accumulated += mouse_x * 0.04f;
				mouse_y_accumulated += mouse_y * 0.04f;

				// clamp it
				mouse_x_accumulated = clamp(mouse_x_accumulated, -500.0f,500.0f);
				mouse_y_accumulated = clamp(mouse_y_accumulated, -500.0f,500.0f);

				// move with our inertia style
				mouse_x = mouse_x_accumulated;
				mouse_y = mouse_y_accumulated;
			}
			CInput::ApplyMouse( viewangles, cmd, mouse_x, mouse_y );	
			// force the mouse to the center, so there's room to move
			ResetMouse();
		}
	}
}