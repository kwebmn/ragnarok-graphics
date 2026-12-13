# The chat microphone's models (uaRO Graphics 3.0.26-beta.16)

Downloaded by uaro-voice.exe when a player asks for them in the game's settings (Alt+O); never part of the package.

- `ggml-small-q5_1.bin.1` + `ggml-small-q5_1.bin.2` = `ggml-small-q5_1.bin` (190085487 bytes, SHA-256
  ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb): OpenAI's Whisper small (MIT), converted and
  quantised by the whisper.cpp project (huggingface.co/ggerganov/whisper.cpp, revision 5359861c). Two pieces: GitHub
  keeps no file of 100 MB.
- `ggml-silero-v6.2.0.bin` (885098 bytes, SHA-256 2aa269b785eeb53a82983a20501ddf7c1d9c48e33ab63a41391ac6c9f7fb6987):
  Silero VAD v6.2.0 (MIT, github.com/snakers4/silero-vad), converted by whisper.cpp
  (huggingface.co/ggml-org/whisper-vad, revision 9ffd54a1).
- `LICENSE-whisper.cpp.txt`: whisper.cpp's licence (MIT); `LICENSE-whisper-model.txt`: OpenAI's Whisper (MIT);
  `LICENSE-silero-vad.txt`: Silero VAD (MIT).
