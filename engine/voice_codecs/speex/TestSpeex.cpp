#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "ivoicecodec.h"

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    HMODULE module = LoadLibraryA(argv[1]);
    if (!module) return 2;
    CreateInterfaceFn factory = reinterpret_cast<CreateInterfaceFn>(GetProcAddress(module, "CreateInterface"));
    if (!factory) return 3;
    int result = 0;
    if (factory("invalid_codec", &result) || result != IFACE_FAILED) return 4;
    for (int quality = 1; quality <= 5; ++quality)
    {
        IVoiceCodec *encoder = static_cast<IVoiceCodec *>(factory("vaudio_speex", &result));
        IVoiceCodec *decoder = static_cast<IVoiceCodec *>(factory("vaudio_speex", &result));
        if (!encoder || !decoder || !encoder->Init(quality) || !decoder->Init(quality)) return 5;
        short input[160], output[160];
        char encoded[128];
        int energy = 0;
        for (int frame = 0; frame < 10; ++frame)
        {
            for (int i = 0; i < 160; ++i)
                input[i] = static_cast<short>(5000 * sin((frame * 160 + i) * 0.21));
            int bytes = encoder->Compress(reinterpret_cast<const char *>(input), 160, encoded, sizeof(encoded), true);
            if (bytes <= 0 || bytes > sizeof(encoded)) return 6;
            int samples = decoder->Decompress(encoded, bytes, reinterpret_cast<char *>(output), sizeof(output));
            if (samples != 160) { printf("Unexpected sample count %d\n", samples); return 7; }
            for (int i = 0; i < samples; ++i) energy += abs(static_cast<int>(output[i]));
        }
        if (!energy || !encoder->ResetState() || !decoder->ResetState()) return 8;
        encoder->Release();
        decoder->Release();
        printf("Quality %d: encode/decode/reset PASS\n", quality);
    }
    FreeLibrary(module);
    return 0;
}
