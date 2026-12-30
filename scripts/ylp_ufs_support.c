/*
 * YLP UFS SUPPORT - board externs for ylp_ufs.c (offline bring-up stage).
 * fbcon markers degrade to printf; sc536/debugger gates closed; minimal static
 * log ring for the flush path; owner/APFS-synth hooks are weak ENOTSUP stubs
 * replaced as those stages land (records/m3/STATUS.md).
 */
#include <sys/types.h>
#include <libkern/libkern.h>
#include <sys/errno.h>
#include <string.h>

void ylp_fbcon_mark(const char *s);
void
ylp_fbcon_mark(const char *s)
{
	if (s) {
		printf("ylp: %s", s);
	}
}

volatile int ylp_sc536_trace_active = 0;
volatile unsigned int ylp_debugger_sync_clean = 0;

#define YLP_LOG_RING_BYTES 65536U
static uint8_t ylp_log_ring[YLP_LOG_RING_BYTES];
static volatile uint64_t ylp_log_ring_bytes;

uint64_t ylp_log_bytes(void);
uint64_t
ylp_log_bytes(void)
{
	return ylp_log_ring_bytes;
}

uint32_t ylp_log_ring_size(void);
uint32_t
ylp_log_ring_size(void)
{
	return YLP_LOG_RING_BYTES;
}

void ylp_log_copy(uint64_t offset, void *dst, size_t len);
void
ylp_log_copy(uint64_t offset, void *dst, size_t len)
{
	if (!dst || offset >= YLP_LOG_RING_BYTES) {
		return;
	}
	if (len > YLP_LOG_RING_BYTES - (size_t)offset) {
		len = YLP_LOG_RING_BYTES - (size_t)offset;
	}
	memcpy(dst, ylp_log_ring + offset, len);
}

__attribute__((weak)) void ylp_panic_snapshot_append_to_log(void) {}
/*
 * Real readiness of the libkern crypto bridge that ylp_vr uses.
 * SHA256_Init/Update/Final and SHA384_Init/Update/Final (corecrypto_sha2.c), rsa_make_pub /
 * rsa_verify_pkcs1v15 (corecrypto_rsa.c) all dispatch through g_crypto_funcs,
 * which com.apple.kec.corecrypto installs with register_crypto_functions() when it
 * starts. Every pointer those wrappers dereference must be non-NULL, otherwise the
 * verifier would fault instead of failing closed. Strong definition on purpose
 * (a weak definition becomes a chained-fixups import XnuPrelink rejects).
 */
#include <libkern/crypto/register_crypto.h>
extern crypto_functions_t g_crypto_funcs;

int ylp_owner_crypto_ready(void);
int
ylp_owner_crypto_ready(void)
{
	static int reported;
	const char *missing = NULL;
	crypto_functions_t f = g_crypto_funcs;

	if (f == NULL) {
		missing = "g_crypto_funcs";
	} else if (f->ccdigest_init_fn == NULL || f->ccdigest_update_fn == NULL) {
		missing = "ccdigest_init/update";
	} else if (f->ccsha256_di == NULL) {
		missing = "ccsha256_di";
	} else if (f->ccsha384_di == NULL) {
		missing = "ccsha384_di";
	} else if (f->ccrsa_make_pub_fn == NULL) {
		missing = "ccrsa_make_pub_fn";
	} else if (f->ccrsa_verify_pkcs1v15_fn == NULL) {
		missing = "ccrsa_verify_pkcs1v15_fn";
	}
	if (missing != NULL) {
		if (!reported) {
			reported = 1;
			ylp_fbcon_mark("vr: crypto missing ");
			ylp_fbcon_mark(missing);
			ylp_fbcon_mark("\n");
		}
		return 0;
	}
	if (reported != 2) {
		reported = 2;
		ylp_fbcon_mark("vr: crypto ready (g_crypto_funcs)\n");
	}
	return 1;
}
__attribute__((weak)) int ylp_owner_publish_mounted_boot_manifest(const char *path)
{
	(void)path;
	return ENOTSUP;
}
__attribute__((weak)) int apfs_synth_mkdir(const char *path)
{
	(void)path;
	return ENOTSUP;
}
__attribute__((weak)) int apfs_synth_alias(const char *path, const char *target)
{
	(void)path;
	(void)target;
	return ENOTSUP;
}
