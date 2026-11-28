/* early.h - what identity.c and activation.c share (vcruntime140_app.dll proxy) */
#ifndef UWPSHIM_EARLY_H
#define UWPSHIM_EARLY_H

#include <windows.h>

void ui_log(const char *fmt, ...);          /* "uwpident: ..." to stderr and the log file */
void ui_trace(const char *fmt, ...);        /* the same, with UWPSHIM_DEBUG only */
void ui_log_line(const char *s, UINT32 len); /* one line to the log file only */
BOOL ui_is_wine(void);                      /* under Wine (TRUE) or on Windows */
const WCHAR *ui_package_dir(void);          /* the folder of AppxManifest.xml, no trailing backslash */

void ui_activation_start(void);             /* activation.c: from DllMain, once the identity is in place */
void ui_bigreserve_start(void);             /* bigreserve.c: the game's huge reservations, top-down (Wine) */

#endif
