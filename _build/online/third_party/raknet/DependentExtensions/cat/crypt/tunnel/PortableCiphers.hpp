// RB4PC: AES-128-CBC (PKCS#7 padding) and HMAC-SHA256 for systems without Windows' bcrypt, which AuthenticatedEncryption
// uses there. AES is the processor's own (AES-NI): every x86-64 that runs Rock Band 4 PC has it, it needs no library, and
// its timing says nothing about the key. Checked against FIPS 197, SP 800-38A and RFC 4231 by somp/test/ciphers_test.cpp.
#ifndef RB4PC_PORTABLE_CIPHERS_HPP
#define RB4PC_PORTABLE_CIPHERS_HPP

#include <stdint.h>
#include <string.h>
#include <wmmintrin.h>

namespace rb4pc {

class Sha256
{
	uint32_t state[8];
	uint8_t block[64];
	uint64_t total;

	static uint32_t Turn(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

	void Mix(const uint8_t *data)
	{
		static const uint32_t K[64] = {
			0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
			0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
			0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
			0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
			0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
			0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
			0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
			0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
		uint32_t w[64];
		for (int i = 0; i < 16; ++i)
			w[i] = ((uint32_t)data[i * 4] << 24) | ((uint32_t)data[i * 4 + 1] << 16) | ((uint32_t)data[i * 4 + 2] << 8) | data[i * 4 + 3];
		for (int i = 16; i < 64; ++i)
		{
			const uint32_t a = w[i - 15], b = w[i - 2];
			w[i] = w[i - 16] + (Turn(a, 7) ^ Turn(a, 18) ^ (a >> 3)) + w[i - 7] + (Turn(b, 17) ^ Turn(b, 19) ^ (b >> 10));
		}
		uint32_t s[8];
		memcpy(s, state, sizeof(s));
		for (int i = 0; i < 64; ++i)
		{
			const uint32_t t1 = s[7] + (Turn(s[4], 6) ^ Turn(s[4], 11) ^ Turn(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
			const uint32_t t2 = (Turn(s[0], 2) ^ Turn(s[0], 13) ^ Turn(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
			memmove(s + 1, s, 7 * sizeof(s[0]));
			s[4] += t1;
			s[0] = t1 + t2;
		}
		for (int i = 0; i < 8; ++i) state[i] += s[i];
	}

public:
	Sha256() : total(0)
	{
		static const uint32_t start[8] = {
			0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
		memcpy(state, start, sizeof(state));
	}

	void Add(const void *data, size_t size)
	{
		const uint8_t *from = static_cast<const uint8_t*>(data);
		while (size)
		{
			const size_t at = total % 64;
			const size_t part = size < 64 - at ? size : 64 - at;
			memcpy(block + at, from, part);
			total += part;
			from += part;
			size -= part;
			if (at + part == 64) Mix(block);
		}
	}

	void Finish(uint8_t *digest)
	{
		const uint64_t bits = total * 8;
		static const uint8_t pad[64] = { 0x80 };
		Add(pad, 1 + (119 - total % 64) % 64);
		uint8_t length[8];
		for (int i = 0; i < 8; ++i) length[i] = (uint8_t)(bits >> (56 - 8 * i));
		Add(length, 8);
		for (int i = 0; i < 32; ++i) digest[i] = (uint8_t)(state[i / 4] >> (24 - 8 * (i % 4)));
	}
};

// HMAC-SHA256(key, first || second), with a key of at most 64 bytes.
inline void HmacSha256(const uint8_t *key, size_t key_bytes, const void *first, size_t first_bytes,
	const void *second, size_t second_bytes, uint8_t *mac)
{
	uint8_t inner_pad[64], outer_pad[64];
	for (size_t i = 0; i < 64; ++i)
	{
		const uint8_t k = i < key_bytes ? key[i] : 0;
		inner_pad[i] = k ^ 0x36;
		outer_pad[i] = k ^ 0x5c;
	}
	uint8_t digest[32];
	Sha256 inner;
	inner.Add(inner_pad, 64);
	inner.Add(first, first_bytes);
	inner.Add(second, second_bytes);
	inner.Finish(digest);
	Sha256 outer;
	outer.Add(outer_pad, 64);
	outer.Add(digest, 32);
	outer.Finish(mac);
}

#define RB4PC_AESNI __attribute__((target("aes,sse2")))

RB4PC_AESNI inline __m128i AesNextKey(__m128i key, __m128i assist)
{
	assist = _mm_shuffle_epi32(assist, 0xff);
	key = _mm_xor_si128(key, _mm_slli_si128(key, 4));
	key = _mm_xor_si128(key, _mm_slli_si128(key, 8));
	return _mm_xor_si128(key, assist);
}

RB4PC_AESNI inline void AesKeys(const uint8_t *key, __m128i *keys)
{
	keys[0] = _mm_loadu_si128(reinterpret_cast<const __m128i*>(key));
#define RB4PC_ROUND(i, rcon) keys[i] = AesNextKey(keys[i - 1], _mm_aeskeygenassist_si128(keys[i - 1], rcon))
	RB4PC_ROUND(1, 0x01); RB4PC_ROUND(2, 0x02); RB4PC_ROUND(3, 0x04); RB4PC_ROUND(4, 0x08); RB4PC_ROUND(5, 0x10);
	RB4PC_ROUND(6, 0x20); RB4PC_ROUND(7, 0x40); RB4PC_ROUND(8, 0x80); RB4PC_ROUND(9, 0x1b); RB4PC_ROUND(10, 0x36);
#undef RB4PC_ROUND
}

// In place, with PKCS#7 padding added. False when the buffer has no room for it; else bytes is the new size.
RB4PC_AESNI inline bool AesCbcEncrypt(const uint8_t *key, const uint8_t *iv, uint8_t *buffer, uint32_t buffer_bytes, uint32_t &bytes)
{
	const uint32_t padding = 16 - bytes % 16;
	if (bytes > buffer_bytes || padding > buffer_bytes - bytes) return false;
	memset(buffer + bytes, (int)padding, padding);
	bytes += padding;
	__m128i keys[11];
	AesKeys(key, keys);
	__m128i last = _mm_loadu_si128(reinterpret_cast<const __m128i*>(iv));
	for (uint32_t at = 0; at < bytes; at += 16)
	{
		__m128i *const block = reinterpret_cast<__m128i*>(buffer + at);
		last = _mm_xor_si128(_mm_xor_si128(last, _mm_loadu_si128(block)), keys[0]);
		for (int i = 1; i < 10; ++i) last = _mm_aesenc_si128(last, keys[i]);
		last = _mm_aesenclast_si128(last, keys[10]);
		_mm_storeu_si128(block, last);
	}
	return true;
}

// In place. False when the size or the padding is wrong; else bytes is the size without the padding.
RB4PC_AESNI inline bool AesCbcDecrypt(const uint8_t *key, const uint8_t *iv, uint8_t *buffer, uint32_t &bytes)
{
	if (!bytes || bytes % 16) return false;
	__m128i keys[11];
	AesKeys(key, keys);
	__m128i last = _mm_loadu_si128(reinterpret_cast<const __m128i*>(iv));
	for (uint32_t at = 0; at < bytes; at += 16)
	{
		__m128i *const block = reinterpret_cast<__m128i*>(buffer + at);
		const __m128i cipher = _mm_loadu_si128(block);
		__m128i x = _mm_xor_si128(cipher, keys[10]);
		for (int i = 9; i > 0; --i) x = _mm_aesdec_si128(x, _mm_aesimc_si128(keys[i]));
		x = _mm_aesdeclast_si128(x, keys[0]);
		_mm_storeu_si128(block, _mm_xor_si128(x, last));
		last = cipher;
	}
	const uint32_t padding = buffer[bytes - 1];
	if (!padding || padding > 16) return false;
	uint8_t wrong = 0;
	for (uint32_t i = 1; i <= padding; ++i) wrong |= buffer[bytes - i] ^ (uint8_t)padding;
	if (wrong) return false;
	bytes -= padding;
	return true;
}

#undef RB4PC_AESNI

} // namespace rb4pc

#endif // RB4PC_PORTABLE_CIPHERS_HPP
