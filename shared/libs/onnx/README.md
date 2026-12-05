# shared/libs/onnx — provider ONNX del motore RAG C

Backend opzionale caricato con `dlopen` dal runtime (`gmb_rag_onnx.c`) quando il provider
attivo ha `kind "onnx"`. Non è una libreria FFI BASIC: non ha `.inc`.

| file | ruolo |
|---|---|
| `src/gmb_onnx.c` | embedding BERT (mean-pool + L2) e cross-encoder (sigmoid) via ORT C API |
| `include/gmb_onnx.h` | API C usata dal runtime |
| `include/onnxruntime_c_api.h` | C API vendored (MIT, vedi `VENDOR.md`) |
| `build.sh` | compila `libgmbonnx` e copia `libonnxruntime` accanto (non versionati) |

Richiede `LLMEnv/LLMToken` (WordPiece, port 1:1 del tokenizer C#) e `unzip`-free: il
runtime ORT si prende dal pacchetto NuGet già usato dal C# o dalla cache
`~/.gmbasic/libs/<rid>/`. Senza `libonnxruntime` l'embedding fallisce con un errore
esplicito (mai un vettore finto).
