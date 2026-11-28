/* uwpshim - package publisher id helpers (storage_pkgid.c); plain C, no Windows headers. */
#ifndef UWPSHIM_STORAGE_PKGID_H
#define UWPSHIM_STORAGE_PKGID_H

#include <stddef.h>
#include <stdint.h>

void uwpshim_sha256(const void *data, size_t len, unsigned char out[32]);
/* publisher: the UTF-16 Publisher string of the AppxManifest Identity (without
 * terminator); out receives the 13-character id + NUL ("8wekyb3d8bbwe" for
 * "CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US"). */
void uwpshim_publisher_id(const uint16_t *publisher, size_t chars, char out[14]);

#endif
