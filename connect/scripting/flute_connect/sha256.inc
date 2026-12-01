#if defined _flute_sha256_included
	#endinput
#endif
#define _flute_sha256_included

// Pure Pawn SHA-256 / HMAC-SHA256 over byte arrays (one byte per cell, masked with 0xFF, so NUL bytes
// and UTF-8 cells stored sign-extended both work). hash_string() cannot do HMAC: the inner digest is raw
// bytes and may contain 0x00. Relies on 32-bit cells wrapping on overflow and on >>> (logical shift).
// Cross-checked against hash_string(Hash_Sha256) by scripting/tests/flute_cs16_selftest.sma. Also holds the
// GameLink signing helpers, shared with the demos plugin.

#define SHA_CTX_STATE	0	// 8 words
#define SHA_CTX_BUF		8	// 64 bytes
#define SHA_CTX_BUFLEN	72
#define SHA_CTX_TOTAL	73
#define SHA_CTX_SIZE	74

stock const g_shaK[64] =
{
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

stock ShaRotr(x, n)
{
	return (x >>> n) | (x << (32 - n));
}

stock ShaInit(ctx[SHA_CTX_SIZE])
{
	ctx[0] = 0x6a09e667; ctx[1] = 0xbb67ae85; ctx[2] = 0x3c6ef372; ctx[3] = 0xa54ff53a;
	ctx[4] = 0x510e527f; ctx[5] = 0x9b05688c; ctx[6] = 0x1f83d9ab; ctx[7] = 0x5be0cd19;
	ctx[SHA_CTX_BUFLEN] = 0;
	ctx[SHA_CTX_TOTAL] = 0;
}

stock ShaBlock(ctx[SHA_CTX_SIZE])
{
	static w[64];
	for (new i = 0; i < 16; i++)
	{
		new p = SHA_CTX_BUF + i * 4;
		w[i] = (ctx[p] << 24) | (ctx[p + 1] << 16) | (ctx[p + 2] << 8) | ctx[p + 3];
	}
	for (new i = 16; i < 64; i++)
	{
		new s0 = ShaRotr(w[i - 15], 7) ^ ShaRotr(w[i - 15], 18) ^ (w[i - 15] >>> 3);
		new s1 = ShaRotr(w[i - 2], 17) ^ ShaRotr(w[i - 2], 19) ^ (w[i - 2] >>> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}

	new a = ctx[0], b = ctx[1], c = ctx[2], d = ctx[3], e = ctx[4], f = ctx[5], g = ctx[6], h = ctx[7];
	for (new i = 0; i < 64; i++)
	{
		new t1 = h + (ShaRotr(e, 6) ^ ShaRotr(e, 11) ^ ShaRotr(e, 25)) + ((e & f) ^ (~e & g)) + g_shaK[i] + w[i];
		new t2 = (ShaRotr(a, 2) ^ ShaRotr(a, 13) ^ ShaRotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
		h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
	}
	ctx[0] += a; ctx[1] += b; ctx[2] += c; ctx[3] += d;
	ctx[4] += e; ctx[5] += f; ctx[6] += g; ctx[7] += h;
}

stock ShaUpdate(ctx[SHA_CTX_SIZE], const data[], len)
{
	for (new i = 0; i < len; i++)
	{
		ctx[SHA_CTX_BUF + ctx[SHA_CTX_BUFLEN]] = data[i] & 0xFF;
		ctx[SHA_CTX_BUFLEN]++;
		if (ctx[SHA_CTX_BUFLEN] == 64)
		{
			ShaBlock(ctx);
			ctx[SHA_CTX_BUFLEN] = 0;
		}
	}
	// ponytail: 32-bit byte counter, messages up to 512 MB — far beyond any request body.
	ctx[SHA_CTX_TOTAL] += len;
}

// out[32] = raw digest bytes.
stock ShaFinal(ctx[SHA_CTX_SIZE], out[32])
{
	new bits = ctx[SHA_CTX_TOTAL] << 3;
	new bitsHigh = ctx[SHA_CTX_TOTAL] >>> 29;
	static const pad80[1] = { 0x80 };
	static const zero[1] = { 0 };
	ShaUpdate(ctx, pad80, 1);
	while (ctx[SHA_CTX_BUFLEN] != 56)
	{
		ShaUpdate(ctx, zero, 1);
	}
	new lenBytes[8];
	lenBytes[0] = (bitsHigh >>> 24) & 0xFF; lenBytes[1] = (bitsHigh >>> 16) & 0xFF;
	lenBytes[2] = (bitsHigh >>> 8) & 0xFF;  lenBytes[3] = bitsHigh & 0xFF;
	lenBytes[4] = (bits >>> 24) & 0xFF;     lenBytes[5] = (bits >>> 16) & 0xFF;
	lenBytes[6] = (bits >>> 8) & 0xFF;      lenBytes[7] = bits & 0xFF;
	ShaUpdate(ctx, lenBytes, 8);

	for (new i = 0; i < 8; i++)
	{
		out[i * 4] = (ctx[i] >>> 24) & 0xFF;
		out[i * 4 + 1] = (ctx[i] >>> 16) & 0xFF;
		out[i * 4 + 2] = (ctx[i] >>> 8) & 0xFF;
		out[i * 4 + 3] = ctx[i] & 0xFF;
	}
}

stock ShaHex(const digest[32], hex[65])
{
	static const digits[] = "0123456789abcdef";
	for (new i = 0; i < 32; i++)
	{
		hex[i * 2] = digits[(digest[i] >> 4) & 0x0F];
		hex[i * 2 + 1] = digits[digest[i] & 0x0F];
	}
	hex[64] = 0;
}

// AMXX's strlen() reads through its 16 KB native string buffer and stops there; signed bodies run longer.
stock FluteLength(const text[])
{
	new len;
	while (text[len])
	{
		len++;
	}
	return len;
}

// Lower-case hex SHA-256 of a string (its bytes up to the terminating 0).
stock Sha256HexString(const text[], hex[65])
{
	new ctx[SHA_CTX_SIZE], digest[32];
	ShaInit(ctx);
	ShaUpdate(ctx, text, FluteLength(text));
	ShaFinal(ctx, digest);
	ShaHex(digest, hex);
}

// Lower-case hex HMAC-SHA256(key, message); key and message are strings (key ≤ 64 bytes, as used by
// PROTOCOL §1.2 where the key is a 64-char hex digest).
stock HmacSha256HexString(const key[], const message[], hex[65])
{
	new ctx[SHA_CTX_SIZE], pad[64], inner[32], digest[32];
	new keyLen = strlen(key);
	if (keyLen > 64)
	{
		keyLen = 64; // ponytail: longer keys must be hashed first (RFC 2104); our key is always 64 bytes.
	}

	for (new i = 0; i < 64; i++)
	{
		pad[i] = ((i < keyLen) ? (key[i] & 0xFF) : 0) ^ 0x36;
	}
	ShaInit(ctx);
	ShaUpdate(ctx, pad, 64);
	ShaUpdate(ctx, message, strlen(message));
	ShaFinal(ctx, inner);

	for (new i = 0; i < 64; i++)
	{
		pad[i] = ((i < keyLen) ? (key[i] & 0xFF) : 0) ^ 0x5c;
	}
	ShaInit(ctx);
	ShaUpdate(ctx, pad, 64);
	ShaUpdate(ctx, inner, 32);
	ShaFinal(ctx, digest);
	ShaHex(digest, hex);
}

// "sha256=<hex>" the site puts on an answer to the request that carried `nonce`. key = Sha256HexString(token).
stock FluteAnswerSignature(const key[], const nonce[], status, const body[], signature[72])
{
	new hash[65], hex[65], message[192];
	Sha256HexString(body, hash);
	formatex(message, charsmax(message), "response^n%s^n%d^n%s", nonce, status, hash);
	HmacSha256HexString(key, message, hex);
	formatex(signature, charsmax(signature), "sha256=%s", hex);
}

// Same time whatever the strings hold: a signature is compared with this, never with equal().
stock bool:FluteSameString(const a[], const b[])
{
	new diff, i;
	for (; a[i] != 0 && b[i] != 0; i++)
	{
		diff |= a[i] ^ b[i];
	}
	return (diff | a[i] | b[i]) == 0;
}

// Millisecond clock: AMXX has none, so the timestamp is get_systime() seconds followed by a per-process
// counter (000..999) that restarts every new second. Strictly increasing within the process; at most
// 999 signed requests per second before it borrows from the next second (still inside the ±60 s skew).
new g_tsSec;
new g_tsMs;

stock FluteNextTimestamp(output[], maxlen)
{
	new now = get_systime();
	if (now > g_tsSec)
	{
		g_tsSec = now;
		g_tsMs = 0;
	}
	else if (++g_tsMs > 999)
	{
		g_tsSec++;
		g_tsMs = 0;
	}
	formatex(output, maxlen, "%d%03d", g_tsSec, g_tsMs);
}

// Names the server without revealing the token or K: the first 32 hex of sha256(K) (PROTOCOL §1.2a).
stock FluteKeyId(const token[], keyId[33])
{
	new key[65], hash[65];
	Sha256HexString(token, key);
	Sha256HexString(key, hash);
	copy(keyId, 32, hash);
}

// target: path plus ?query exactly as on the request line. The nonce is signed so it cannot be moved to another request.
stock FluteRequestSignature(const key[], const ts[], const method[], const target[], const bodyHash[], const nonce[],
	signature[65])
{
	static message[768];
	formatex(message, charsmax(message), "%s^n%s^n%s^n%s^n%s", ts, method, target, bodyHash, nonce);
	HmacSha256HexString(key, message, signature);
}
