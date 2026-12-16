/* native/lsp/gmb_lsp.h — Language Server (LSP) per GMBASIC, in C (tool `gmblsp`).
 * Trasporto JSON-RPC su stdio (Content-Length framing) + ciclo di vita LSP.
 * Condivide il modello documento con GUI/TUI (gmb_ide), il catalogo comandi
 * (gmb_ide_cmd: `gmb/commands` + workspace/executeCommand) e il lexer C
 * (gmb_lexer) per i diagnostici.
 */
#ifndef GMB_LSP_H
#define GMB_LSP_H

/* Esegue il loop del language server su stdin/stdout finché exit. Ritorna exit code. */
int gmb_lsp_run(void);

#endif
