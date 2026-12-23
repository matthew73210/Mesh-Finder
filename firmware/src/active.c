#include "active.h"

#include <errno.h>
#include <string.h>

#include <monocypher.h>
#include <monocypher-ed25519.h>
#include <psa/crypto.h>
#include <zephyr/random/random.h>
#include <zephyr/sys/byteorder.h>

enum {
	DIRECT_DISCOVERY = (0x0b << 2) | 2,
	DIRECT_ANON_REQUEST = (0x07 << 2) | 2,
	DIRECT_RESPONSE = (0x01 << 2) | 2,
	DISCOVER_REQUEST = 0x80,
	DISCOVER_REPLY = 0x90,
	CLOCK_REQUEST = 0x03,
	BLOCK_BYTES = 16,
	MAC_BYTES = 2,
	DISCOVER_REPLY_BYTES = 40,
	PING_REPLY_BYTES = 22,
};

void active_discover_request(uint8_t frame[ACTIVE_DISCOVER_BYTES], uint32_t tag)
{
	memset(frame, 0, ACTIVE_DISCOVER_BYTES);
	frame[0] = DIRECT_DISCOVERY;
	frame[2] = DISCOVER_REQUEST;
	frame[3] = (1 << ACTIVE_ROLE_REPEATER) | (1 << ACTIVE_ROLE_SENSOR);
	sys_put_le32(tag, &frame[4]);
}

bool active_reply_candidate(const uint8_t *frame, size_t length)
{
	return (length == DISCOVER_REPLY_BYTES && frame[0] == DIRECT_DISCOVERY &&
		frame[1] == 0 && (frame[2] & 0xf0) == DISCOVER_REPLY) ||
	       (length == PING_REPLY_BYTES && frame[0] == DIRECT_RESPONSE && frame[1] == 0);
}

bool active_decode_discovery(const uint8_t *frame, size_t length, uint32_t tag,
			     struct meshcore_advert *node, int *remote_snr_qdb)
{
	if (length != DISCOVER_REPLY_BYTES || frame[0] != DIRECT_DISCOVERY ||
	    !active_reply_candidate(frame, length) || sys_get_le32(&frame[4]) != tag) {
		return false;
	}
	const uint8_t role = frame[2] & 0x0f;
	const uint8_t zero[MESHCORE_KEY_BYTES] = {0};

	if ((role != ACTIVE_ROLE_REPEATER && role != ACTIVE_ROLE_SENSOR) ||
	    memcmp(&frame[8], zero, sizeof(zero)) == 0) {
		return false;
	}
	*node = (struct meshcore_advert){.role = role, .path = ADVERT_ZERO_HOP};
	memcpy(node->key, &frame[8], sizeof(node->key));
	*remote_snr_qdb = (int8_t)frame[3];
	return true;
}

static bool aes_block(const uint8_t secret[32], bool encrypt,
		      const uint8_t input[BLOCK_BYTES], uint8_t output[BLOCK_BYTES])
{
	psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
	psa_key_id_t key;
	size_t written;
	const psa_algorithm_t algorithm = PSA_ALG_ECB_NO_PADDING;

	psa_set_key_type(&attributes, PSA_KEY_TYPE_AES);
	psa_set_key_usage_flags(&attributes, encrypt ? PSA_KEY_USAGE_ENCRYPT : PSA_KEY_USAGE_DECRYPT);
	psa_set_key_algorithm(&attributes, algorithm);
	if (psa_import_key(&attributes, secret, BLOCK_BYTES, &key) != PSA_SUCCESS) {
		return false;
	}
	const psa_status_t rc = encrypt ?
		psa_cipher_encrypt(key, algorithm, input, BLOCK_BYTES, output, BLOCK_BYTES, &written) :
		psa_cipher_decrypt(key, algorithm, input, BLOCK_BYTES, output, BLOCK_BYTES, &written);

	psa_destroy_key(key);
	return rc == PSA_SUCCESS && written == BLOCK_BYTES;
}

static bool block_mac(const uint8_t secret[32], const uint8_t cipher[BLOCK_BYTES],
		      uint8_t mac[MAC_BYTES])
{
	psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
	psa_key_id_t key;
	uint8_t digest[32];
	size_t written;
	const psa_algorithm_t algorithm = PSA_ALG_HMAC(PSA_ALG_SHA_256);

	psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
	psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);
	psa_set_key_algorithm(&attributes, algorithm);
	if (psa_import_key(&attributes, secret, 32, &key) != PSA_SUCCESS) {
		return false;
	}
	const psa_status_t rc = psa_mac_compute(key, algorithm, cipher, BLOCK_BYTES, digest,
					       sizeof(digest), &written);

	psa_destroy_key(key);
	if (rc == PSA_SUCCESS && written == sizeof(digest)) {
		memcpy(mac, digest, MAC_BYTES);
	}
	crypto_wipe(digest, sizeof(digest));
	return rc == PSA_SUCCESS && written == sizeof(digest);
}

int active_ping_request(struct active_probe *probe, uint8_t frame[ACTIVE_PING_BYTES],
			const uint8_t target[MESHCORE_KEY_BYTES], uint32_t tag)
{
	uint8_t seed[32];

	if (sys_csrand_get(seed, sizeof(seed)) != 0) {
		return -EIO;
	}
	uint8_t expanded[64];
	uint8_t signing_key[64];
	uint8_t target_x[32];
	uint8_t plain[BLOCK_BYTES] = {0};
	const uint8_t zero[32] = {0};

	frame[0] = DIRECT_ANON_REQUEST;
	frame[1] = 0;
	frame[2] = target[0];
	crypto_sha512(expanded, seed, sizeof(seed));
	crypto_ed25519_key_pair(signing_key, &frame[3], seed);
	crypto_wipe(signing_key, sizeof(signing_key));
	crypto_wipe(seed, sizeof(seed));
	crypto_eddsa_to_x25519(target_x, target);
	crypto_x25519(probe->secret, expanded, target_x);
	crypto_wipe(expanded, sizeof(expanded));

	sys_put_le32(tag, plain);
	plain[4] = CLOCK_REQUEST;
	/* Byte 5 requests an empty direct return path. */
	if (crypto_verify32(probe->secret, zero) == 0 ||
	    !aes_block(probe->secret, true, plain, &frame[37]) ||
	    !block_mac(probe->secret, &frame[37], &frame[35])) {
		active_clear_probe(probe);
		return -EIO;
	}
	probe->tag = tag;
	probe->requester_hash = frame[3];
	memcpy(probe->target, target, sizeof(probe->target));
	return 0;
}

bool active_decode_ping(const struct active_probe *probe, const uint8_t *frame,
			size_t length, struct active_reply *reply)
{
	uint8_t expected[MAC_BYTES];
	uint8_t plain[BLOCK_BYTES];

	if (length != PING_REPLY_BYTES || !active_reply_candidate(frame, length) ||
	    frame[2] != probe->requester_hash || frame[3] != probe->target[0] ||
	    !block_mac(probe->secret, &frame[6], expected) ||
	    ((expected[0] ^ frame[4]) | (expected[1] ^ frame[5])) != 0 ||
	    !aes_block(probe->secret, false, &frame[6], plain) ||
	    sys_get_le32(plain) != probe->tag) {
		return false;
	}
	reply->clock = sys_get_le32(&plain[4]);
	reply->status = plain[8];
	return true;
}

void active_clear_probe(struct active_probe *probe)
{
	crypto_wipe(probe, sizeof(*probe));
}
