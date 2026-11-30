/* gmb_onnx.h — provider embedding/cross-encoder ONNX per il motore RAG C.
 *
 * DLL opzionale (come HDF5/GFX): il runtime la carica con dlopen quando il provider
 * attivo ha kind "onnx". Nessuna dipendenza obbligatoria per chi non usa ONNX.
 */
#ifndef GMB_ONNX_H
#define GMB_ONNX_H

#ifdef __cplusplus
extern "C" {
#endif

/* Embedding BERT-style: vocab.txt (WordPiece, port LLMToken), input_ids/attention_mask,
 * mean-pool su last_hidden_state (o output già pooled), normalizzazione L2.
 * Ritorna 0 su successo, -1 su errore (messaggio in gmb_onnx_last_error). */
int gmb_onnx_embed(const char* model_path, const char* vocab_path, const char* text,
                   int dimensions, int max_seq_len, float* out);

/* Cross-encoder: [CLS] query [SEP] document [SEP] con token_type_ids, logit → sigmoid.
 * Ritorna 0 su successo, -1 su errore. */
int gmb_onnx_rerank(const char* model_path, const char* vocab_path, const char* query,
                    const char* document, int max_seq_len, float* out_score);

const char* gmb_onnx_last_error(void);

#ifdef __cplusplus
}
#endif

#endif /* GMB_ONNX_H */
