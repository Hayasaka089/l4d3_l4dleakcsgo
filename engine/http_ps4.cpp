// Native PS4 demo/HLTV HTTP transport. Preserve the existing completion payload
// while replacing Steam request ownership and dispatch with actual libcurl I/O.
#if defined(_PS4)
#include "http_ps4.h"
#include <curl/curl.h>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <cstring>
#include <cstdio>
#include <limits>
namespace
{
const size_t kMaxBody = 64*1024*1024;
const size_t kMaxRequests = 32;
const size_t kMaxBuffered = 64*1024*1024;
struct Request
{
 size_t* buffered = nullptr;
 CURL* easy = nullptr;
 curl_slist* headers = nullptr;
 EHTTPMethod method;
 std::string url;
 std::vector<uint8> post, body;
 CCallbackBase* callback = nullptr;
 SteamAPICall_t call = 0;
 long timeout = 60, status = 0;
 bool sent = false, attached = false, complete = false, delivered = false;
 CURLcode result = CURLE_OK;
 ~Request() { if(buffered) *buffered -= post.size()+body.size(); if(easy) curl_easy_cleanup(easy); curl_slist_free_all(headers); }
};
struct Transport
{
 std::recursive_mutex mutex;
 size_t buffered = 0;
 std::map<HTTPRequestHandle, std::unique_ptr<Request>> requests;
 CURLM* multi = nullptr;
 uint32 nextRequest = 0;
 SteamAPICall_t nextCall = 0;
 bool pumping = false;
 Transport() { if(curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK) multi = curl_multi_init(); }
 ~Transport()
 {
  for(auto& entry : requests) if(entry.second->attached) curl_multi_remove_handle(multi, entry.second->easy);
  requests.clear();
  if(multi) curl_multi_cleanup(multi);
  // curl's process-global state is shared with the engine download thread.
 }
 Request* Find(HTTPRequestHandle handle)
 { auto it = requests.find(handle); return it == requests.end() ? nullptr : it->second.get(); }
};
Transport& State() { static Transport state; return state; }
size_t WriteBody(char* bytes, size_t size, size_t count, void* user)
{
 Request* request = static_cast<Request*>(user);
 if(size && count > (std::numeric_limits<size_t>::max)()/size) return 0;
 const size_t length = size*count;
 if(length > kMaxBody-request->body.size() || length > kMaxBuffered-*request->buffered) return 0;
 try { request->body.insert(request->body.end(), bytes, bytes+length); }
 catch(...) { return 0; }
 *request->buffered += length;
 return length;
}
bool CleanHeader(const char* value)
{ return value && !strchr(value, '\r') && !strchr(value, '\n'); }
}
CPS4HTTPClient* PS4HTTPClient() { static CPS4HTTPClient client; return &client; }
HTTPRequestHandle CPS4HTTPClient::CreateHTTPRequest(EHTTPMethod method, const char* url)
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 // HTTPS requires a native TLS/trust backend; do not pretend it is available.
 if(!state.multi || !url || strncmp(url, "http://", 7) ||
    (method != k_EHTTPMethodGET && method != k_EHTTPMethodPOST) || state.requests.size() >= kMaxRequests) return 0;
 try
 {
  std::unique_ptr<Request> request(new Request);
  request->buffered = &state.buffered; request->method = method; request->url = url;
  request->easy = curl_easy_init();
  if(!request->easy) return 0;
  do { ++state.nextRequest; } while(!state.nextRequest || state.Find(state.nextRequest));
  const HTTPRequestHandle handle = state.nextRequest;
  state.requests.emplace(handle, std::move(request));
  return handle;
 }
 catch(...) { return 0; }
}
bool CPS4HTTPClient::SetHTTPRequestNetworkActivityTimeout(HTTPRequestHandle handle, uint32 seconds)
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 Request* request = state.Find(handle);
 if(!request || request->sent || !seconds || seconds > 3600) return false;
 request->timeout = seconds; return true;
}
bool CPS4HTTPClient::SetHTTPRequestHeaderValue(HTTPRequestHandle handle, const char* name, const char* value)
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 Request* request = state.Find(handle);
 if(!request || request->sent || !CleanHeader(name) || !*name || strchr(name, ':') || !CleanHeader(value)) return false;
 try
 {
  const std::string line = std::string(name)+": "+value;
  curl_slist* headers = curl_slist_append(request->headers, line.c_str());
  if(!headers) return false;
  request->headers = headers; return true;
 }
 catch(...) { return false; }
}
bool CPS4HTTPClient::SetHTTPRequestRawPostBody(HTTPRequestHandle handle, const char* type, uint8* data, uint32 size)
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 Request* request = state.Find(handle);
 if(!request || request->sent || request->method != k_EHTTPMethodPOST || size > kMaxBody || (!data && size)) return false;
 if(!SetHTTPRequestHeaderValue(handle, "Content-Type", type)) return false;
 if(size > kMaxBuffered-state.buffered+request->post.size()) return false;
 try {
  std::vector<uint8> body; if(size) body.assign(data, data+size);
  state.buffered = state.buffered-request->post.size()+size; request->post.swap(body);
 }
 catch(...) { return false; }
 return true;
}
bool CPS4HTTPClient::SendHTTPRequest(HTTPRequestHandle handle, SteamAPICall_t* call)
{
 if(!call) return false; *call = k_uAPICallInvalid;
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 Request* request = state.Find(handle);
 if(!request || request->sent) return false;
 CURL* easy = request->easy;
#define PS4_HTTP_OPTION(option, value) if(curl_easy_setopt(easy, option, value) != CURLE_OK) return false
 PS4_HTTP_OPTION(CURLOPT_URL, request->url.c_str());
 PS4_HTTP_OPTION(CURLOPT_NOSIGNAL, 1L);
 PS4_HTTP_OPTION(CURLOPT_CONNECTTIMEOUT, request->timeout);
 PS4_HTTP_OPTION(CURLOPT_LOW_SPEED_LIMIT, 1L);
 PS4_HTTP_OPTION(CURLOPT_LOW_SPEED_TIME, request->timeout);
 PS4_HTTP_OPTION(CURLOPT_PROTOCOLS_STR, "http");
 PS4_HTTP_OPTION(CURLOPT_FOLLOWLOCATION, 0L);
 PS4_HTTP_OPTION(CURLOPT_HTTPHEADER, request->headers);
 PS4_HTTP_OPTION(CURLOPT_WRITEFUNCTION, &WriteBody);
 PS4_HTTP_OPTION(CURLOPT_WRITEDATA, request);
 if(request->method == k_EHTTPMethodPOST)
 {
  PS4_HTTP_OPTION(CURLOPT_POST, 1L);
  PS4_HTTP_OPTION(CURLOPT_POSTFIELDS, request->post.empty() ? "" : reinterpret_cast<const char*>(request->post.data()));
  PS4_HTTP_OPTION(CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(request->post.size()));
 }
#undef PS4_HTTP_OPTION
 if(curl_multi_add_handle(state.multi, easy) != CURLM_OK) return false;
 do { ++state.nextCall; } while(!state.nextCall);
 request->call = state.nextCall; request->sent = request->attached = true;
 *call = request->call; return true;
}
bool CPS4HTTPClient::GetHTTPResponseBodySize(HTTPRequestHandle handle, uint32* size)
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 Request* request = state.Find(handle);
 if(!request || !request->complete || !size) return false;
 *size = static_cast<uint32>(request->body.size()); return true;
}
bool CPS4HTTPClient::GetHTTPResponseBodyData(HTTPRequestHandle handle, uint8* data, uint32 size)
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 Request* request = state.Find(handle);
 if(!request || !request->complete || size != request->body.size() || (!data && size)) return false;
 if(size) memcpy(data, request->body.data(), size); return true;
}
bool CPS4HTTPClient::ReleaseHTTPRequest(HTTPRequestHandle handle)
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 Request* request = state.Find(handle); if(!request) return false;
 if(request->attached) curl_multi_remove_handle(state.multi, request->easy);
 state.requests.erase(handle); return true;
}
bool CPS4HTTPClient::RegisterCallResult(CCallbackBase* callback, SteamAPICall_t call)
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 if(!callback || callback->GetICallback() != HTTPRequestCompleted_t::k_iCallback ||
    callback->GetCallbackSizeBytes() != sizeof(HTTPRequestCompleted_t)) return false;
 for(auto& entry : state.requests)
  if(entry.second->sent && entry.second->call == call && !entry.second->callback && !entry.second->delivered)
  { entry.second->callback = callback; return true; }
 return false;
}
void CPS4HTTPClient::UnregisterCallResult(CCallbackBase* callback, SteamAPICall_t call)
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 for(auto& entry : state.requests)
  if(entry.second->call == call && entry.second->callback == callback) entry.second->callback = nullptr;
}
void CPS4HTTPClient::RunFrame()
{
 Transport& state = State(); std::lock_guard<std::recursive_mutex> lock(state.mutex);
 if(!state.multi || state.pumping) return;
 state.pumping = true;
 struct PumpGuard { bool& flag; ~PumpGuard() { flag = false; } } guard{state.pumping};
 int running = 0;
 const CURLMcode result = curl_multi_perform(state.multi, &running);
 int remaining = 0;
 while(CURLMsg* message = curl_multi_info_read(state.multi, &remaining))
 {
  if(message->msg != CURLMSG_DONE) continue;
  for(auto& entry : state.requests)
   if(entry.second->easy == message->easy_handle)
   {
    Request& request = *entry.second;
    request.result = message->data.result;
    if(request.result != CURLE_OK) fprintf(stderr, "PS4 HTTP transfer failed: %s\n", curl_easy_strerror(request.result));
    curl_easy_getinfo(request.easy, CURLINFO_RESPONSE_CODE, &request.status);
    curl_multi_remove_handle(state.multi, request.easy);
    request.attached = false; request.complete = true; break;
   }
 }
 if(result != CURLM_OK)
  for(auto& entry : state.requests) if(entry.second->attached)
  {
   curl_multi_remove_handle(state.multi, entry.second->easy);
   entry.second->attached = false; entry.second->complete = true;
   entry.second->result = CURLE_RECV_ERROR;
  }
 // Rescan after each callback: dispatch may release any request or create more.
 // Recursive locking permits those calls while excluding concurrent cancellation.
 for(size_t dispatched = 0; dispatched < kMaxRequests; ++dispatched)
 {
  Request* ready = nullptr; HTTPRequestHandle handle = 0;
  for(auto& entry : state.requests) if(entry.second->complete && entry.second->callback)
  { ready = entry.second.get(); handle = entry.first; break; }
  if(!ready) break;
  HTTPRequestCompleted_t response = {};
  response.m_hRequest = handle;
  response.m_bRequestSuccessful = ready->result == CURLE_OK;
  response.m_eStatusCode = static_cast<EHTTPStatusCode>(ready->status);
  response.m_unBodySize = static_cast<uint32>(ready->body.size());
  CCallbackBase* callback = ready->callback;
  const SteamAPICall_t call = ready->call;
  ready->callback = nullptr; ready->delivered = true;
  callback->Run(&response, !response.m_bRequestSuccessful, call);
 }
}
#endif



