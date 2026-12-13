# whisper.cpp in uaRO Graphics

whisper.cpp v1.9.6 (github.com/ggml-org/whisper.cpp, tag v1.9.6, MIT - LICENSE here): the library and ggml's CPU
backend only - `src/`, `include/`, `cmake/`, `ggml/` without the other backends and the other processors' code
(`ggml/src/ggml-cpu/arch/x86` only). Built by `src/voice/CMakeLists.txt` into `uaro-voice.exe` (the chat's
microphone, 3.0.26-beta.16).

## Patches

1. `whisper_state_set_audio_ctx` (include/whisper.h, src/whisper.cpp): the encoder's window for
   `whisper_lang_auto_detect_with_state`. `whisper_full` sets `exp_n_audio_ctx` from its params only after its own
   language detection, so a detection before it would encode the whole 30 s (or the previous phrase's window);
   uaro-voice detects among Ukrainian, Russian and English itself, on the phrase's own window.
