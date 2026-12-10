// SPDX-License-Identifier: GPL-2.0-only
/*
 * A stand-in for an external vocoder library, for testing imbe-vocoder's
 * --external path. Same four exports; fixed outputs that are easy to spot:
 * encode emits the bit pattern 1,0,1,0... (codeword 0xAA x 11), decode
 * outputs 1234 for that codeword and 0 for anything else.
 * AMBE_STUB_CRASH=1 makes encode crash; AMBE_STUB_HANG=1 makes it hang.
 */
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

int16_t ambe_init_enc(void *state, int mode, int16_t full_init)
{
	(void)state; (void)mode; (void)full_init;
	return 0;
}

int16_t ambe_init_dec(void *state, int mode)
{
	(void)state; (void)mode;
	return 0;
}

int16_t ambe_voice_enc(int16_t *frame, int16_t mode, const int16_t *pcm, int16_t nsamp,
		       int flags, int pack, int16_t *tone_info, void *state)
{
	(void)mode; (void)pcm; (void)nsamp; (void)flags; (void)tone_info; (void)state;
	if (getenv("AMBE_STUB_CRASH"))
		raise(SIGSEGV);
	if (getenv("AMBE_STUB_HANG"))
		for (;;)
			pause();
	if (pack & 1)
		for (int i = 0; i < 88; i++)
			frame[i] = (i & 1) == 0;
	return 2;
}

int16_t ambe_voice_dec(int16_t *pcm, int16_t nsamp, int16_t *frame, int16_t mode,
		       int flags, int16_t src_in_state, void *state)
{
	int match = 1;

	(void)mode; (void)flags; (void)src_in_state; (void)state;
	for (int i = 0; i < 88; i++)
		if (frame[i] != ((i & 1) == 0))
			match = 0;
	for (int i = 0; i < nsamp; i++)
		pcm[i] = match ? 1234 : 0;
	return 0;
}
