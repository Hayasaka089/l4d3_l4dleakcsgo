"""Load the built x64 voice codec and round-trip real PCM through its interface."""
from pathlib import Path
import ctypes as C
import math
import os
import struct

ROOT = Path(__file__).resolve().parents[2]
directory = ROOT/'engine/voice_codecs/speex/build_terror/x64/Release'
handles = [os.add_dll_directory(str(ROOT.parent/'game/bin/x64'))]
module = C.CDLL(str(directory/'vaudio_speex.dll'), winmode=0x1100)
factory = module.CreateInterface
factory.argtypes = [C.c_char_p, C.POINTER(C.c_int)]
factory.restype = C.c_void_p
pcm = struct.pack('<3200h', *(int(math.sin(i*2*math.pi*440/8000)*8000) for i in range(3200)))
for quality in range(1, 6):
    status = C.c_int(-1)
    codec = factory(b'vaudio_speex', C.byref(status))
    assert codec and status.value == 0
    vtable = C.cast(codec, C.POINTER(C.POINTER(C.c_void_p)))[0]
    method = lambda slot, result, *args: C.WINFUNCTYPE(result, C.c_void_p, *args)(vtable[slot])
    # IVoiceCodec has a protected virtual destructor in slot zero.
    initialize = method(1, C.c_bool, C.c_int)
    release = method(2, None)
    compress = method(3, C.c_int, C.c_void_p, C.c_int, C.c_void_p, C.c_int, C.c_bool)
    decompress = method(4, C.c_int, C.c_void_p, C.c_int, C.c_void_p, C.c_int)
    reset = method(5, C.c_bool)
    assert initialize(codec, quality)
    encoded, decoded = C.create_string_buffer(8192), C.create_string_buffer(16384)
    length = compress(codec, pcm, 3200, encoded, len(encoded), True)
    assert 0 < length < len(encoded)
    samples = decompress(codec, encoded, length, decoded, len(decoded))
    assert samples == 3200, samples
    values = struct.unpack('<3200h', decoded.raw[:6400])
    assert sum(x*x for x in values) > 100000
    assert reset(codec)
    release(codec)
    print(f'PASS: Speex quality {quality}, 3200 PCM samples -> {length} bytes -> 3200 samples, reset/release')
