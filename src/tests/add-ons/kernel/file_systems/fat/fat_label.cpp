/*
 * Copyright 1999-2001, Be Incorporated.   All Rights Reserved.
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define _KERNEL
extern "C"
{
#include "sys/namei.h"
#include "sys/param.h"

#include "fs/msdosfs/bootsect.h"
#include "fs/msdosfs/bpb.h"
#include "fs/msdosfs/direntry.h"
#include "fs/msdosfs/fat.h"
#include "fs/msdosfs/msdosfsmount.h"
}

#include "encodings.h"


struct iconv_functions* msdosfs_iconv;


status_t
encode_label(struct msdosfsmount* fatVolume, const u_char* src, size_t srcLen, uint8* dst)
{
	status_t result = label_to_fat(src, dst, fatVolume);
	if (result != B_OK) {
		printf("label_to_fat failed.\n");
		return B_ERROR;
	}

	printf("\toem label as chars [");
	for (uint32 i = 0; i < 11; ++i) {
		unsigned char c = dst[i];
		if (i < 10)
			printf("%c ", c);
		else
			printf("%c", c);
	}
	printf("]\n");

	printf("\toem label as hex bytes [");
	for (uint32 i = 0; i < 11; ++i) {
		uint8 c = dst[i];
		if (i < 10)
			printf("%02hX ", c);
		else
			printf("%02hX", c);
	}
	printf("]\n");

	return B_OK;
}


status_t
decode_label(struct msdosfsmount* fatVolume, uint8* oemLabel, u_char* utf8Label)
{
	int written = label_from_fat(oemLabel, utf8Label, fatVolume);

	printf("\tUTF-8 string [%s] of length %d\n", utf8Label, written);

	return B_OK;
}


int
main(int argc, char** argv)
{
	if (argc != 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
		printf("Tests the translation of a UTF-8 string to an 11-byte OEM code page label, "
			   "using 3 methods corresponding to the kernel_code_page options.\n"
			   "Usage: %s [name]\n",
			argv[0]);
		return 0;
	}

	struct msdosfsmount fatVolume;
	fatVolume.pm_flags = 0;

	const u_char* utf8Input = reinterpret_cast<u_char*>(argv[1]);
	size_t utf8Length = strlen(argv[1]);
	uint8 oemLabel[11];
	u_char roundTripUtf8[34];
		// 34 bytes is sufficient if we are only testing CP 850 and SJIS

	printf("Encoding in CP 850\n");
	fatVolume.pm_flags |= MSDOSFS_CP850;
	status_t result = encode_label(&fatVolume, utf8Input, utf8Length, oemLabel);
	if (result == B_OK) {
		printf("Decoding from CP 850\n");
		decode_label(&fatVolume, oemLabel, roundTripUtf8);
	}

	printf("Encoding in SJIS\n");
	fatVolume.pm_flags &= ~MSDOSFS_CP850;
	fatVolume.pm_flags |= MSDOSFS_SJIS;
	result = encode_label(&fatVolume, utf8Input, utf8Length, oemLabel);
	if (result == B_OK) {
		printf("Decoding from SJIS\n");
		decode_label(&fatVolume, oemLabel, roundTripUtf8);
	}

	printf("Encoding in CP 850 or SJIS, depending on detection of Japanese characters\n");
	fatVolume.pm_flags &= ~MSDOSFS_SJIS;
	result = encode_label(&fatVolume, utf8Input, utf8Length, oemLabel);
	if (result == B_OK) {
		printf("Decoding from CP 850\n");
		decode_label(&fatVolume, oemLabel, roundTripUtf8);
	}

	return 0;
}
