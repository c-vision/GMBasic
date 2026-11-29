' tool.inc — namespace TOOL (registry dei tool CUA) via FFI.
'
' Il motore canonico è il registry C in gmb_agent_runtime (tool_registry.c), esposto da
' `libgmb_bsp` tramite gli adattatori `ofx_tool_*` (native/gmb_vm_c/gmb_cua_ffi.c).
' Dal 2026-11-29 IL/PCode NON usano più il registry C# (`ToolSearchNative`): il canone è
' il registry C, lo stesso che gli agenti delle gambe C usano.
'
' Uso: IMPORT TOOL
'
' Nomi e arità storici:
'   SEARCH(query) -> STRING (JSON array dei tool)
'   REGISTER(name, description) -> DOUBLE (1 = ok, 0 = errore)

NAMESPACE TOOL

PUBLIC DECLARE FUNCTION SEARCH LIB "gmb_bsp" ALIAS "ofx_tool_search" (query AS STRING) AS STRING
PUBLIC DECLARE FUNCTION REGISTER LIB "gmb_bsp" ALIAS "ofx_tool_register" (name AS STRING, description AS STRING) AS DOUBLE
