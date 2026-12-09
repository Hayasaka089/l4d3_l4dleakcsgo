// Software capture controls. These affect engine samples, never OS headset state.
#ifdef _PS4
#include "tier0/platform.h"
#include "voice_mixer_controls.h"
#include <math.h>
static unsigned s_volume = 65536, s_mute = 0;
short PS4_ApplyVoiceCaptureControls( short sample )
{
 if ( __atomic_load_n(&s_mute, __ATOMIC_ACQUIRE) ) return 0;
 const unsigned volume = __atomic_load_n(&s_volume, __ATOMIC_ACQUIRE);
 return (short)((int)sample * (int)volume / 65536);
}
class CPS4VoiceMixerControls : public IMixerControls
{
public:
 bool GetValue_Float(Control control, float &value)
 {
  if(control == MicVolume) { value = __atomic_load_n(&s_volume, __ATOMIC_ACQUIRE) / 65536.0f; return true; }
  if(control == MicMute) { value = (float)__atomic_load_n(&s_mute, __ATOMIC_ACQUIRE); return true; }
  return false; // Hardware microphone boost is not supported by this software path.
 }
 bool SetValue_Float(Control control, float value)
 {
  if(!isfinite(value) || value < 0 || value > 1) return false;
  if(control == MicVolume) { __atomic_store_n(&s_volume, (unsigned)(value * 65536.0f), __ATOMIC_RELEASE); return true; }
  if(control == MicMute) { __atomic_store_n(&s_mute, value != 0 ? 1u : 0u, __ATOMIC_RELEASE); return true; }
  return false;
 }
 bool SelectMicrophoneForWaveInput() { return false; } // No Windows mixer routing on PS4.
};
IMixerControls *g_pMixerControls = NULL;
void InitMixerControls()
{
 if(!g_pMixerControls) g_pMixerControls = new CPS4VoiceMixerControls;
}
void ShutdownMixerControls()
{
 delete g_pMixerControls; g_pMixerControls = NULL;
 __atomic_store_n(&s_volume, 65536u, __ATOMIC_RELEASE);
 __atomic_store_n(&s_mute, 0u, __ATOMIC_RELEASE);
}
#endif
