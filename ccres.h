/* ccres.h

   Copyright (c) 2003-2003 Dave Appleby
   Copyright (c) 2003-2007 John Tytgat

   This file is part of CCres.

   CCres is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.

   CCres is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with CCres; if not, write to the Free Software
   Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#ifndef CCRES_HEADER_INCLUDED
#define CCRES_HEADER_INCLUDED

#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#include <oslib/fileswitch.h>
#include <oslib/gadget.h>
#include <oslib/osfile.h>
#include <oslib/saveas.h>
#include <oslib/toolbox.h>
#include <oslib/wimp.h>

#define VERSION "1.18 (28-Dec-2026)"
#define APPNAME	"CCres"

#define RESF	0x46534552

#define MAX_PATH	1024

#define ELEMENTS(a) (sizeof(a)/sizeof(a[0]))
#define ALIGN(n) (((n)+3)&~3)

//***************************************************************************

enum {
	iol_MSG = 1,	// toolbox_RELOCATE_MSG_REFERENCE (which is 2, not this value)
	iol_STRING,		// toolbox_RELOCATE_STRING_REFERENCE (which is 1, not this value)
	iol_SPRITE,		// toolbox_RELOCATE_SPRITE_AREA_REFERENCE
	iol_OBJECT,		// toolbox_RELOCATE_OBJECT_OFFSET, but without entry in text file
	iol_CHARPTR,		// bodge for iol_OBJECT also needing string; string held in a fixed size
				// field of nData bytes, which may be filled without a terminator, or
				// if nData is negative, a terminated string in a field of -nData bytes
	iol_BITS,		// unsigned int
	iol_INT,		// signed int
	iol_SHORT,		// 16 bit int
	iol_BYTE,		// unsigned char
	iol_FLAGS,		// zero or more int symbols OR'd together
	iol_BFLAGS,		// zero or more byte symbols OR'd together
	iol_ENUM,		// single int symbol
	iol_BOX,		// four consecutive ints
	iol_COORD,		// two consecutive ints
	iol_OSCOL,		// os_colour (int) value
	iol_CMP,		// component (mix of ENUM & INT)
	iol_ESG,		// ESG selection group OR'd with wimp_icon_flags (bits 16-20)
	iol_WCOL,		// wimp_colours - similar to BENUM, but extracted to share data with iol_BCOLS
	iol_BCOLS,		// button fg/bg wimp_colours OR'd with wimp_icon_flags (bits 24-27, 28-31)
	iol_TSTRING,	// Template string (0d terminated)
	iol_IFLAGS		// Icon flags (mix of flags & button type)
};

// modifiers for iol_BITS
enum {
	bits_ACTION = 1,	// use value of -1 if unset
	bits_EVAL		// use Eval rather than atoi()
};

// The following should in fact be defined in OSLib but aren't in 6.50
// release :
typedef struct toolbox_relocatable_object_base toolbox_relocatable_object_base;
struct toolbox_relocatable_object_base
   {  int string_table_offset;
      int message_table_offset;
      int relocation_table_offset;
      toolbox_resource_file_object_base rf_obj;
   };

typedef struct {
	char *pstr;
	int ref, max;
} STRINGTABLE;

typedef struct {
	int offset, type;
} RELOC;

typedef struct {
	RELOC *pReloc;
	int ref, max;
} RELOCTABLE;

typedef struct {
	int nTable;
	char *pszEntry;
	int nEntry;
	char *pszLimit;
	int nLimit;
} STRINGLIST;

typedef struct {
	int nTable;
	char *pszEntry;
	int nEntry;
	const void *pData;
	int nData;
} OBJECTLIST;

typedef struct {
	bool fRunning;			// see check_quit()
	bool fThrowback;
	bool fUnsafeLoad;
	bool fDescribe;			// annotate decoded text with field descriptions (see Skeleton.h)
	int returnStatus;
	wimp_t task;
	char *pszIn;
        char *pszOut;
	int cbIn, cbOut;
	bits nFiletypeIn, nFiletypeOut;
	STRINGTABLE StringTable, MessageTable;
	RELOCTABLE RelocTable;
	const char *pszBody;		// body of the object being decoded, and
	const int *pnRelocs;		// ...its relocation table (NULL if it has none)
	int cbBody;
	toolbox_o idBaricon, idSaveAs;		// toolbox objects created from res file
	osspriteop_area * pSprites;		// ...and sprite area
	toolbox_block tb;			// ...easy-access toolbox block
	union {
		saveas_action_save_to_file_block sa;
		toolbox_action ta;		// ...and action data
		wimp_block wb;
	} poll;
	char achTextFile[MAX_PATH];
} DATA;

typedef void (* action_handler)(DATA *data);
typedef int  (* text2object)(DATA *data, char *pszIn, toolbox_relocatable_object_base *object);
typedef void (* object2text)(DATA *data, FILE * hf, toolbox_resource_file_object_base *object, char *pszStringTable, char *pszMessageTable, int cbObject);
typedef int  (* text2gadget)(DATA *data, char *pszIn, int nOffset, gadget_object_base *gadget);
typedef void (* gadget2text)(DATA *data, FILE *hf, gadget_object_base * gadget, char *pszStringTable, char *pszMessageTable, int cbGadget);

typedef struct {
	toolbox_class class_no;
	object2text o2t;
	text2object t2o;
	char *name;
	int size;		// size of the object body, as written by t2o (for the skeleton)
	int version;		// object version to use in the skeleton
} CLASSES;

typedef struct {
	toolbox_class class_no;
	gadget2text g2t;
	text2gadget t2g;
	char *name;
	int size;		// size of the gadget, as written by t2g (for the skeleton)
} GADGETS;

typedef struct {
	bits flag;
	char *pstr;
} FLAGS;

#endif
