/* gmb_clock_ffi.c — adattatori FFI per le letture del namespace CLOCK.
 *
 * Lo stato dell'orologio a passo fisso vive nel runtime condiviso (`gmb_clock_frame_*`,
 * `gmb_runtime_c/src/gmb_clock.c`): VM/C e C99Native lo chiamano direttamente, IL/PCode
 * passavano da `CommonLib.ClockNative` (P/Invoke). Con `shared/include/clock.inc` tutte e
 * quattro le gambe passano da qui — libgmb_bsp, stessa core condivisa.
 */
#include "gmb_clock.h"

double ofx_clock_dt(void) { return gmb_clock_frame_dt(); }
double ofx_clock_alpha(void) { return gmb_clock_frame_alpha(); }
double ofx_clock_fps(void) { return gmb_clock_frame_fps(); }
double ofx_clock_scale(void) { return gmb_clock_frame_scale(); }
