# onnxruntime (vendored, solo header) — `libgmbonnx`

- **Componente**: ONNX Runtime C API (header) + runtime nativo (dylib/so).
- **Versione**: 1.28.0 (verificata con 1.21.0).
- **Origine**: pacchetto NuGet `Microsoft.ML.OnnxRuntime` (usato dal C#), cartella
  `build/native/include/` e `runtimes/<rid>/native/`.
- **Licenza**: MIT (ONNX Runtime). Gli header conservano il copyright Microsoft.
- **Nel repo**: `include/onnxruntime_c_api.h` + `include/onnxruntime_error_code.h`
  (le sole dipendenze del C API). Le dylib native **non** sono versionate
  (`libonnxruntime.*`, `libgmbonnx.*` in `.gitignore`): le mette `build.sh` copiandole
  dalla cache NuGet o da `~/.gmbasic/libs/<rid>/`.
- **Aggiornamento**: sostituire i due header con quelli della nuova versione e ricompilare;
  la dylib nativa deve essere della stessa major/minor dell'header (`ORT_API_VERSION`).
