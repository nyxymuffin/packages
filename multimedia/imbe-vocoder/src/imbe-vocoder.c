// SPDX-License-Identifier: GPL-2.0-only
/*
 * imbe-vocoder: P25 88-bit IMBE frame codec for openmanetd.
 *
 * Runs as a separate process so openmanetd (GPLv3) never links the
 * GPL-2.0-only dvmvocoder library. One process serves one stream:
 *
 *   imbe-vocoder [--external LIB] encode
 *                         stdin: 160 int16 samples, 8 kHz mono (320 bytes)
 *                         stdout: one 11-byte IMBE codeword
 *   imbe-vocoder [--external LIB] decode
 *                         stdin: one 11-byte IMBE codeword
 *                         stdout: 160 int16 samples, 8 kHz mono (320 bytes)
 *
 * Samples are in the host's native byte order. The process exits 0 on a
 * clean EOF at a frame boundary and 1 on any error.
 *
 * --external LIB uses an operator-supplied vocoder library exporting
 * ambe_init_enc/ambe_init_dec/ambe_voice_enc/ambe_voice_dec, called the way
 * Sidetone and the Windows console call it. It is never shipped with this
 * package. A library that is missing, isn't one, or crashes or hangs on a
 * test frame (tried in a child process) is skipped with a message on
 * stderr, and dvmvocoder is used instead. Both produce the same 88-bit
 * IMBE codeword, so nodes using either interoperate.
 */
#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define SAMPLES_PER_FRAME 160
#define PCM_BYTES (SAMPLES_PER_FRAME * 2)
#define CODEWORD_BYTES 11

/* dvmvocoder's C entry points (vocoder/MBEEncoder.h, MBEDecoder.h). Those
 * headers declare C++ classes, so the prototypes are repeated here. */
typedef struct MBEEncoder MBEEncoder;
typedef struct MBEDecoder MBEDecoder;

enum { ENCODE_88BIT_IMBE = 1 };
enum { DECODE_88BIT_IMBE = 1 };

MBEEncoder *MBEEncoder_Create(int mode);
void MBEEncoder_Encode(MBEEncoder *enc, int16_t *samples, uint8_t *codeword);
void MBEEncoder_Delete(MBEEncoder *enc);

MBEDecoder *MBEDecoder_Create(int mode);
int32_t MBEDecoder_Decode(MBEDecoder *dec, uint8_t *codeword, int16_t *samples);
void MBEDecoder_Delete(MBEDecoder *dec);

/* The external library's entry points (cdecl). */
typedef int16_t (*ambe_init_enc_fn)(void *state, int mode, int16_t full_init);
typedef int16_t (*ambe_init_dec_fn)(void *state, int mode);
typedef int16_t (*ambe_voice_enc_fn)(int16_t *frame, int16_t mode, const int16_t *pcm,
				    int16_t nsamp, int flags, int pack, int16_t *tone_info,
				    void *state);
typedef int16_t (*ambe_voice_dec_fn)(int16_t *pcm, int16_t nsamp, int16_t *frame,
				    int16_t mode, int flags, int16_t src_in_state, void *state);

static struct {
	ambe_init_enc_fn init_enc;
	ambe_init_dec_fn init_dec;
	ambe_voice_enc_fn voice_enc;
	ambe_voice_dec_fn voice_dec;
} ext;

#define EXT_STATE_BYTES 0x1800 /* the encoder writes up to 0x1386 */
#define EXT_BITS 88            /* full rate (mode 0) is the IMBE codeword */
#define EXT_FRAME_SHORTS 176   /* one int16 per bit; the codec also writes a
				* 28-byte tail past its 68-byte record */
#define EXT_ENC_FLAGS (0x40 | 0x2000) /* noise suppression + AGC, as the console */
#define EXT_HALF 80

static _Alignas(16) uint8_t ext_state[EXT_STATE_BYTES];

static int ext_load(const char *path)
{
	void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);

	if (h == NULL) {
		fprintf(stderr, "imbe-vocoder: can't load %s: %s\n", path, dlerror());
		return -1;
	}

	ext.init_enc = (ambe_init_enc_fn)dlsym(h, "ambe_init_enc");
	ext.init_dec = (ambe_init_dec_fn)dlsym(h, "ambe_init_dec");
	ext.voice_enc = (ambe_voice_enc_fn)dlsym(h, "ambe_voice_enc");
	ext.voice_dec = (ambe_voice_dec_fn)dlsym(h, "ambe_voice_dec");
	if (!ext.init_enc || !ext.init_dec || !ext.voice_enc || !ext.voice_dec) {
		fprintf(stderr, "imbe-vocoder: %s isn't a vocoder library (no ambe_voice_enc/dec)\n", path);
		dlclose(h);
		memset(&ext, 0, sizeof(ext));
		return -1;
	}

	return 0;
}

static void ext_encode(const int16_t *pcm, uint8_t *cw)
{
	int16_t frame[EXT_FRAME_SHORTS] = { 0 };
	/* The Windows console passes 8192 here; it is only read with flag 0x4000. */
	int16_t *tone = (int16_t *)(intptr_t)8192;

	ext.voice_enc(frame, 0, pcm, EXT_HALF, EXT_ENC_FLAGS, 0, tone, ext_state);
	ext.voice_enc(frame, 0, pcm + EXT_HALF, EXT_HALF, EXT_ENC_FLAGS, 1, tone, ext_state);

	memset(cw, 0, CODEWORD_BYTES);
	for (int i = 0; i < EXT_BITS; i++)
		cw[i >> 3] |= (uint8_t)((frame[i] & 1) << (7 - (i & 7)));
}

static void ext_decode(const uint8_t *cw, int16_t *pcm)
{
	int16_t frame[EXT_FRAME_SHORTS] = { 0 };

	for (int i = 0; i < EXT_BITS; i++)
		frame[i] = (cw[i >> 3] >> (7 - (i & 7))) & 1;

	ext.voice_dec(pcm, EXT_HALF, frame, 0, 0, 0, ext_state);
	ext.voice_dec(pcm + EXT_HALF, EXT_HALF, frame, 0, 0, 1, ext_state);
}

/* ext_check runs one frame through both directions in a child process, so
 * a library that crashes or hangs costs only the child. */
static int ext_check(const char *path)
{
	int status;
	pid_t pid = fork();

	if (pid < 0)
		return -1;

	if (pid == 0) {
		int16_t pcm[SAMPLES_PER_FRAME];
		uint8_t cw[CODEWORD_BYTES];

		alarm(2);
		if (ext_load(path) != 0)
			_exit(1);
		for (int i = 0; i < SAMPLES_PER_FRAME; i++)
			pcm[i] = (int16_t)((i % 27) * 200 - 2600); /* a 296 Hz sawtooth */
		ext.init_enc(ext_state, 0, 1);
		ext_encode(pcm, cw);
		memset(ext_state, 0, sizeof(ext_state));
		ext.init_dec(ext_state, 0);
		ext_decode(cw, pcm);
		_exit(0);
	}

	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR)
			return -1;
	}

	if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
		return 0;

	if (WIFSIGNALED(status))
		fprintf(stderr, "imbe-vocoder: %s failed its test frame (signal %d)\n", path,
			WTERMSIG(status));

	return -1;
}

/* use_external loads the library for this process; nonzero means use it. */
static int use_external(const char *path)
{
	if (path == NULL)
		return 0;

	if (ext_check(path) != 0 || ext_load(path) != 0) {
		fprintf(stderr, "imbe-vocoder: not using %s; using dvmvocoder\n", path);
		return 0;
	}

	fprintf(stderr, "imbe-vocoder: using external vocoder %s\n", path);

	return 1;
}

/* read_full returns 1 for a full frame, 0 for EOF before any byte, -1 on
 * error or a truncated frame. */
static int read_full(void *buf, size_t len)
{
	size_t got = 0;

	while (got < len) {
		ssize_t n = read(STDIN_FILENO, (char *)buf + got, len - got);
		if (n == 0)
			return got == 0 ? 0 : -1;
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -1;
		}
		got += (size_t)n;
	}

	return 1;
}

static int write_full(const void *buf, size_t len)
{
	size_t put = 0;

	while (put < len) {
		ssize_t n = write(STDOUT_FILENO, (const char *)buf + put, len - put);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -1;
		}
		put += (size_t)n;
	}

	return 0;
}

static int run_encode(int external)
{
	int16_t pcm[SAMPLES_PER_FRAME];
	uint8_t cw[CODEWORD_BYTES];
	MBEEncoder *enc = NULL;
	int rc;

	if (external)
		ext.init_enc(ext_state, 0, 1);
	else if ((enc = MBEEncoder_Create(ENCODE_88BIT_IMBE)) == NULL)
		return 1;

	while ((rc = read_full(pcm, sizeof(pcm))) == 1) {
		memset(cw, 0, sizeof(cw));
		if (external)
			ext_encode(pcm, cw);
		else
			MBEEncoder_Encode(enc, pcm, cw);
		if (write_full(cw, sizeof(cw)) != 0) {
			rc = -1;
			break;
		}
	}

	if (enc != NULL)
		MBEEncoder_Delete(enc);

	return rc == 0 ? 0 : 1;
}

static int run_decode(int external)
{
	uint8_t cw[CODEWORD_BYTES];
	int16_t pcm[SAMPLES_PER_FRAME];
	MBEDecoder *dec = NULL;
	int rc;

	if (external)
		ext.init_dec(ext_state, 0);
	else if ((dec = MBEDecoder_Create(DECODE_88BIT_IMBE)) == NULL)
		return 1;

	while ((rc = read_full(cw, sizeof(cw))) == 1) {
		memset(pcm, 0, sizeof(pcm));
		if (external)
			ext_decode(cw, pcm);
		else
			MBEDecoder_Decode(dec, cw, pcm);
		if (write_full(pcm, sizeof(pcm)) != 0) {
			rc = -1;
			break;
		}
	}

	if (dec != NULL)
		MBEDecoder_Delete(dec);

	return rc == 0 ? 0 : 1;
}

int main(int argc, char **argv)
{
	const char *external = NULL;
	const char *mode;

	if (argc == 4 && strcmp(argv[1], "--external") == 0) {
		external = argv[2];
		mode = argv[3];
	} else if (argc == 2) {
		mode = argv[1];
	} else {
		mode = "";
	}

	if (strcmp(mode, "encode") == 0)
		return run_encode(use_external(external));
	if (strcmp(mode, "decode") == 0)
		return run_decode(use_external(external));

	fprintf(stderr, "usage: %s [--external LIB] encode|decode\n", argv[0]);

	return 2;
}
