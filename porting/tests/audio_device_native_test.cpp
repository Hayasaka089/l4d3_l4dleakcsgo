#include "basetypes.h"
#include "soundsystem/lowlevel.h"
#include <stdio.h>
extern void InitCOM();
int main()
{
 InitCOM();
 int count = Audio_EnumerateXAudio2Devices(NULL,0);
 printf("Active render endpoints: %d\n",count);
 if(count <= 0) return 2;
 CUtlVector<audio_device_description_t> devices; devices.SetCount(count);
 int read = Audio_EnumerateXAudio2Devices(devices.Base(),count);
 if(read <= 0 || read > count) return 3;
 for(int i=0;i<read;++i) {
  if(!devices[i].m_deviceName[0] || !devices[i].m_friendlyName[0] || !devices[i].m_bIsAvailable || !devices[i].m_nChannelCount) return 4;
  printf("Endpoint %d: %s, %u channels, default=%d\n",i,devices[i].m_friendlyName,(unsigned)devices[i].m_nChannelCount,devices[i].m_bIsDefault);
 }
 audio_device_init_params_t params; params.Defaults(); params.OverrideDevice(&devices[0]);
 IAudioDevice2 *device=Audio_CreateXAudio2Device(params);
 if(!device) return 5;
 bool valid=device->IsActive() && device->ChannelCount()>0 && !V_wcscmp(device->GetDeviceID(),devices[0].m_deviceName);
 delete device;
 if(!valid) return 6;
 printf("PASS: native endpoint enumeration, selected endpoint ID, XAudio2 voice creation and shutdown.\n");
 return 0;
}
