#pragma once
// Optional engine service for Steam-compressed lobby voice. No client ABI changes.
#define ENGINE_LOBBY_VOICE_VERSION "EngineLobbyVoice001"
class IEngineLobbyVoice
{
public:
    virtual bool BeginLobbyVoice() = 0;
    virtual void PlayLobbyVoice(int talker, const void *data, unsigned int bytes) = 0;
    virtual void StopLobbyTalker(int talker) = 0;
    virtual void EndLobbyVoice() = 0;
};
