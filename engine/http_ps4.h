#pragma once
#if defined(_PS4)
#include "steam/steam_api.h"
#include "steam/isteamhttp.h"
// Native HTTP transport used by demo streaming and HLTV. Results are pumped
// from the host frame; no Steam client service or global Steam callback registry.
class CPS4HTTPClient
{
public:
 HTTPRequestHandle CreateHTTPRequest(EHTTPMethod method, const char* url);
 bool SetHTTPRequestNetworkActivityTimeout(HTTPRequestHandle request, uint32 seconds);
 bool SetHTTPRequestHeaderValue(HTTPRequestHandle request, const char* name, const char* value);
 bool SetHTTPRequestRawPostBody(HTTPRequestHandle request, const char* type, uint8* data, uint32 size);
 bool SendHTTPRequest(HTTPRequestHandle request, SteamAPICall_t* call);
 bool GetHTTPResponseBodySize(HTTPRequestHandle request, uint32* size);
 bool GetHTTPResponseBodyData(HTTPRequestHandle request, uint8* data, uint32 size);
 bool ReleaseHTTPRequest(HTTPRequestHandle request);
 bool RegisterCallResult(CCallbackBase* callback, SteamAPICall_t call);
 void UnregisterCallResult(CCallbackBase* callback, SteamAPICall_t call);
 void RunFrame();
};
CPS4HTTPClient* PS4HTTPClient();
#endif
