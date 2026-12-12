/*
 * Copyright 2005-2007 Marcus Overhagen
 * Distributed under the terms of the MIT License.
 *
 * PS/2 bus manager
 *
 * Authors (in chronological order):
 *		Marcus Overhagen (marcus@overhagen.de)
 */


#include "PS2.h"
#include "ps2_common.h"


static status_t
std_ops(int32 op, ...)
{
	switch (op) {
		case B_MODULE_INIT:
		case B_MODULE_UNINIT:
			return B_OK;
		default:
			return B_ERROR;
	}
}


static ps2_module_info ps2_module = {
	{
		{
			B_PS2_MODULE_NAME,
			B_KEEP_LOADED,
			std_ops
		},
		NULL
	},
	&ps2_init,
	&ps2_uninit,
};


module_info *modules[] = {
	(module_info *)&ps2_module,
	NULL
};
