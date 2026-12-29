/* _Generic.c

   Copyright (c) 2026 Charles Ferguson (Gerph)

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

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ccres.h"
#include "Error.h"
#include "Library.h"
#include "Utils.h"
#include "_Generic.h"
#include "_Object.h"

/* Most bytes which the body of a generic object may have */
#define GENERIC_BODY_MAX 0x10000

/* Bytes in a word of the body */
#define WORD_SIZE ((int) sizeof(int32_t))

/* Value of a string or message reference when there is no string */
#define NO_STRING (-1)

/* Kind of a part of the body which is not relocated */
#define RELOCATE_NONE 0

/* Most characters of a field name to include in an error message */
#define FIELD_SHOWN_MAX 64

/* The kinds of word which the body is made of. Each is written as the name,
   the byte offset within the body, and a colon. */
typedef struct {
	const char *pszName;
	int nRelocation;		// kind of relocation, or RELOCATE_NONE
} PARTS;

static const PARTS Parts[] = {
	{"word.",        RELOCATE_NONE                         },
	{"string.",      toolbox_RELOCATE_STRING_REFERENCE     },
	{"message.",     toolbox_RELOCATE_MSG_REFERENCE        },
	{"sprite_area.", toolbox_RELOCATE_SPRITE_AREA_REFERENCE},
	{"offset.",      toolbox_RELOCATE_OBJECT_OFFSET        }
};

static const OBJECTLIST GenericHeaderList[] = {
	{iol_BITS, "class:", offsetof(toolbox_resource_file_object_base, class_no), NULL, 0}
};

/* Fields which are not parts of the body, and are read by name */
static const char * const HeaderFields[] = {
	"header_flags:", "version:", "object_name:", "class:"
};


/*******************************************************************
 Function:      is_header_field
 Description:   Say whether a line gives one of the fields which are
                not part of the body.
 Parameters:    pszLine = start of the field's name
 Returns:       true if it does
 ******************************************************************/
static bool is_header_field(const char *pszLine)
{
	int n;

	for (n = 0; n < ELEMENTS(HeaderFields); n++) {
		if (strncmp(pszLine, HeaderFields[n], strlen(HeaderFields[n])) == 0) {
			return true;
		}
	}
	return false;
}


/*******************************************************************
 Function:      parse_part
 Description:   Read the name of a part of the body, as a kind and an
                offset, such as "word.12:".
 Parameters:    pszLine = start of the name
                pnOffset = updated with the offset
                ppszValue = updated with the start of the value
 Returns:       the kind of part, or NULL if it is not one
 ******************************************************************/
static const PARTS *parse_part(char *pszLine, int *pnOffset, char **ppszValue)
{
	const PARTS *pPart;
	char *p;
	int n, nOffset;

	for (n = 0; n < ELEMENTS(Parts); n++) {
		pPart = &Parts[n];
		if (strncmp(pszLine, pPart->pszName, strlen(pPart->pszName)) != 0) {
			continue;
		}
		p = pszLine + strlen(pPart->pszName);
		if (*p < '0' || *p > '9') {
			return NULL;
		}
		nOffset = 0;
		while (*p >= '0' && *p <= '9') {
			/* Stop growing once it is too large, so that it cannot wrap */
			if (nOffset < GENERIC_BODY_MAX) {
				nOffset = nOffset * 10 + (*p - '0');
			}
			p++;
		}
		if (*p != ':') {
			return NULL;
		}
		*pnOffset = nOffset;
		*ppszValue = p + 1;
		return pPart;
	}
	return NULL;
}


/*******************************************************************
 Function:      put_reference
 Description:   Add a string to the string or message table.
 Parameters:    data = conversion state
                nRelocation = kind of reference, which selects the table
                pszValue = the text, normally in quotes; nothing at all
                           means that there is no string
 Returns:       the reference to store in the body
 ******************************************************************/
static int32_t put_reference(DATA *data, int nRelocation, char *pszValue)
{
	STRINGTABLE *pTable;
	int ref;

	if (*pszValue == '\0') {
		return NO_STRING;
	}
	pTable = (nRelocation == toolbox_RELOCATE_MSG_REFERENCE) ? &data->MessageTable : &data->StringTable;
	pszValue = remove_quotes(data, pszValue);
	/* Room for the string and its terminator */
	if (!ensure_string_table(pTable, strlen(pszValue) + 1)) {
		error(data, "Unable to allocate memory for string table");
		return NO_STRING;
	}
	ref = pTable->ref;
	pTable->ref += my_strcpy(&pTable->pstr[ref], pszValue) + 1;
	return ref;
}


/*******************************************************************
 Function:      put_number
 Description:   Read a number which is the whole of a field's value.
 Parameters:    data = conversion state
                pszValue = the value
 Returns:       the number, or 0 if there is an error (reported)
 ******************************************************************/
static int32_t put_number(DATA *data, char *pszValue)
{
	char *p = pszValue;
	int32_t nValue;

	nValue = my_atoi(&p);
	if (p == pszValue) {
		report(data, pszValue, "Missing number");
		return 0;
	}
	while (*p == ' ') {
		p++;
	}
	if ((unsigned char) *p > ' ') {
		report(data, pszValue, "Unexpected text after number '%.*s'", FIELD_SHOWN_MAX, pszValue);
	}
	return nValue;
}


int generic_t2g(DATA *data, char *pszIn, toolbox_relocatable_object_base *object)
{
	const PARTS *pPart;
	char *pBody, *pUsed, *p, *pszEnd, *pszValue;
	int32_t nValue;
	int cbBody, n, nOffset;

	put_objects(data, pszIn, 0, (char *) &object->rf_obj, GenericHeaderList, ELEMENTS(GenericHeaderList));

	if ((pUsed = MyAlloc(GENERIC_BODY_MAX / WORD_SIZE)) == NULL) {
		error(data, "Unable to allocate necessary memory");
		return 0;
	}
	pBody = (char *) (object + 1);
	cbBody = 0;
	pszEnd = &data->pszIn[data->cbIn];
	p = pszIn;
	while (p < pszEnd && *p != '}') {
		if ((unsigned char) *p <= ' ') {
			p++;
			continue;
		}
		if (*p != '#' && !is_header_field(p)) {
			if ((pPart = parse_part(p, &nOffset, &pszValue)) == NULL) {
				report(data, p, "Unknown field '%.*s' in generic_object", FIELD_SHOWN_MAX, p);
			} else if (nOffset % WORD_SIZE != 0) {
				report(data, p, "Offset %d of '%s' is not a multiple of %d", nOffset, pPart->pszName, WORD_SIZE);
			} else if (nOffset + WORD_SIZE > GENERIC_BODY_MAX) {
				report(data, p, "Offset of '%s' is beyond the largest body of %d bytes", pPart->pszName, GENERIC_BODY_MAX);
			} else if (pUsed[nOffset / WORD_SIZE]) {
				report(data, p, "Offset %d is given more than once", nOffset);
			} else {
				pUsed[nOffset / WORD_SIZE] = 1;
				if (nOffset + WORD_SIZE > cbBody) {
					cbBody = nOffset + WORD_SIZE;
				}
				if (pPart->nRelocation == toolbox_RELOCATE_STRING_REFERENCE || pPart->nRelocation == toolbox_RELOCATE_MSG_REFERENCE) {
					nValue = put_reference(data, pPart->nRelocation, pszValue);
				} else {
					nValue = put_number(data, pszValue);
				}
				memcpy(&pBody[nOffset], &nValue, WORD_SIZE);
				if (pPart->nRelocation != RELOCATE_NONE && !add_to_reloc_table(&data->RelocTable, nOffset, pPart->nRelocation)) {
					error(data, "Unable to allocate memory for relocation table");
				}
			}
		}
		/* On to the end of the line, which may hold a brace in its value */
		while (p < pszEnd && (unsigned char) *p >= ' ') {
			p++;
		}
	}

	/* A gap is more likely to be a line lost than a word meant to be zero */
	for (n = 0; n < cbBody / WORD_SIZE; n++) {
		if (!pUsed[n]) {
			report(data, pszIn, "Nothing is given for offset %d of generic_object", n * WORD_SIZE);
			break;
		}
	}
	MyFree(pUsed);
	return cbBody;
}


/*******************************************************************
 Function:      find_relocation
 Description:   Find how a word of the body is relocated.
 Parameters:    data = conversion state
                nOffset = offset of the word in the body
 Returns:       the kind of part, which is a plain word if the word is
                not relocated
 ******************************************************************/
static const PARTS *find_relocation(const DATA *data, int nOffset)
{
	int n, nPart;

	if (data->pnRelocs != NULL) {
		for (n = 0; n < data->pnRelocs[0]; n++) {
			if (data->pnRelocs[1 + 2 * n] != nOffset) {
				continue;
			}
			for (nPart = 0; nPart < ELEMENTS(Parts); nPart++) {
				if (Parts[nPart].nRelocation == data->pnRelocs[2 + 2 * n] && Parts[nPart].nRelocation != RELOCATE_NONE) {
					return &Parts[nPart];
				}
			}
		}
	}
	return &Parts[0];
}


/*******************************************************************
 Function:      check_relocations
 Description:   Report any relocations which the text form cannot hold.
 Parameters:    data = conversion state
                cbBody = size of the body in bytes
 Returns:       none
 ******************************************************************/
static void check_relocations(DATA *data, int cbBody)
{
	int n, nKind, nOffset;

	if (data->pnRelocs == NULL) {
		return;
	}
	for (n = 0; n < data->pnRelocs[0]; n++) {
		nOffset = data->pnRelocs[1 + 2 * n];
		nKind = data->pnRelocs[2 + 2 * n];
		if (nOffset < 0 || nOffset % WORD_SIZE != 0 || nOffset > cbBody - WORD_SIZE) {
			error(data, "Relocation at offset %d is not a word of the object's body (%d bytes), and is omitted", nOffset, cbBody);
		} else if (nKind < toolbox_RELOCATE_STRING_REFERENCE || nKind > toolbox_RELOCATE_OBJECT_OFFSET) {
			error(data, "Relocation at offset %d is of unknown kind %d, and is omitted", nOffset, nKind);
		}
	}
}


void generic_g2t(DATA *data, FILE *hf, toolbox_resource_file_object_base *object, char *pszStringTable, char *pszMessageTable, int cbObject)
{
	const PARTS *pPart;
	const char *pBody;
	char *pszTable;
	int32_t nValue;
	int nOffset;

	get_objects(data, hf, pszStringTable, pszMessageTable, (const char *) object, GenericHeaderList, ELEMENTS(GenericHeaderList), 1, sizeof(*object));
	check_relocations(data, cbObject);

	pBody = (const char *) (object + 1);
	for (nOffset = 0; nOffset + WORD_SIZE <= cbObject; nOffset += WORD_SIZE) {
		memcpy(&nValue, &pBody[nOffset], WORD_SIZE);
		pPart = find_relocation(data, nOffset);
		fprintf(hf, "  %s%d:", pPart->pszName, nOffset);
		switch (pPart->nRelocation) {
			case toolbox_RELOCATE_STRING_REFERENCE:
			case toolbox_RELOCATE_MSG_REFERENCE:
				/* Unlike the fields of known classes, no string and an
				   empty string are kept apart, as the class may treat them
				   differently */
				if (nValue >= 0) {
					pszTable = (pPart->nRelocation == toolbox_RELOCATE_MSG_REFERENCE) ? pszMessageTable : pszStringTable;
					fprintf(hf, "\"%s\"", string_from_table(pszTable, nValue));
				}
				break;
			case toolbox_RELOCATE_OBJECT_OFFSET:
				fprintf(hf, "%d", (int) nValue);
				break;
			default:
				fprintf(hf, "&%x", (unsigned int) nValue);
				break;
		}
		fputs("\n", hf);
	}
	if (nOffset != cbObject) {
		error(data, "Body of generic_object is %d bytes, which is not a whole number of words; the rest is omitted", cbObject);
	}
}
