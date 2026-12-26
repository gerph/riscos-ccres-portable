/* _Object.c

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

#include <stdint.h>
#include <string.h>
#include <strings.h>

#include <oslib/ddeutils.h>

#include "ccres.h"
#include "Error.h"
#include "Eval.h"
#include "Library.h"
#include "Utils.h"
#include "_Object.h"

/* Spare bytes kept at the end of a string table when it is enlarged */
#define STRINGTABLE_HEADROOM 256

/* Most characters of a string to include in a warning message, so that
   the message fits the buffer used by report() */
#define WARNING_STRING_MAX 200

/* Most characters of a flag or value name to include in an error message */
#define NAME_SHOWN_MAX 64

static const FLAGS ObjectHeaderFlags[] = {
	{toolbox_OBJECT_CREATE_ON_LOAD, "toolbox_OBJECT_CREATE_ON_LOAD"},
	{toolbox_OBJECT_SHOW_ON_CREATE, "toolbox_OBJECT_SHOW_ON_CREATE"},
	{toolbox_OBJECT_SHARED        , "toolbox_OBJECT_SHARED"        },
	{toolbox_OBJECT_ANCESTOR      , "toolbox_OBJECT_ANCESTOR"      }
};

static const OBJECTLIST ObjectHeaderList[] = {
	{iol_FLAGS, "header_flags:", offsetof(toolbox_resource_file_object_base, flags),   ObjectHeaderFlags, ELEMENTS(ObjectHeaderFlags)},
	{iol_INT,   "version:",      offsetof(toolbox_resource_file_object_base, version), NULL,              0                          },
	{iol_CHARPTR,  "object_name:",  offsetof(toolbox_resource_file_object_base, name),    NULL,              -12                        }
};

// Icon flags to be masked with 0xFFF + 0xE00000 :
static const FLAGS WimpIconFlags[] = {
	{wimp_ICON_TEXT                                                , "wimp_ICON_TEXT"               },
	{wimp_ICON_SPRITE                                              , "wimp_ICON_SPRITE"             },
	{wimp_ICON_BORDER                                              , "wimp_ICON_BORDER"             },
	{wimp_ICON_HCENTRED                                            , "wimp_ICON_HCENTRED"           },
	{wimp_ICON_VCENTRED                                            , "wimp_ICON_VCENTRED"           },
	{wimp_ICON_FILLED                                              , "wimp_ICON_FILLED"             },
	{wimp_ICON_ANTI_ALIASED                                        , "wimp_ICON_ANTI_ALIASED"       },
	{wimp_ICON_NEEDS_HELP                                          , "wimp_ICON_NEEDS_HELP"         },
	{wimp_ICON_INDIRECTED                                          , "wimp_ICON_INDIRECTED"         },
	{wimp_ICON_RJUSTIFIED                                          , "wimp_ICON_RJUSTIFIED"         },
	{wimp_ICON_ALLOW_ADJUST                                        , "wimp_ICON_ALLOW_ADJUST"       },
	{wimp_ICON_HALF_SIZE                                           , "wimp_ICON_HALF_SIZE"          },

	{wimp_ICON_SELECTED                                            , "wimp_ICON_SELECTED"           },
	{wimp_ICON_SHADED                                              , "wimp_ICON_SHADED"             },
	{wimp_ICON_DELETED                                             , "wimp_ICON_DELETED"            }
};

// Icon flags to be masked with wimp_ICON_BUTTON_TYPE
static const FLAGS WimpIconType[] = {
	{(wimp_BUTTON_ALWAYS            << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_ALWAYS"           },
	{(wimp_BUTTON_REPEAT            << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_REPEAT"           },
	{(wimp_BUTTON_CLICK             << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_CLICK"            },
	{(wimp_BUTTON_RELEASE           << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_RELEASE"          },
	{(wimp_BUTTON_DOUBLE_CLICK      << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_DOUBLE_CLICK"     },
	{(wimp_BUTTON_CLICK_DRAG        << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_CLICK_DRAG"       },
	{(wimp_BUTTON_RELEASE_DRAG      << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_RELEASE_DRAG"     },
	{(wimp_BUTTON_DOUBLE_DRAG       << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_DOUBLE_DRAG"      },
	{(wimp_BUTTON_MENU_ICON         << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_MENU_ICON"        },
	{(wimp_BUTTON_DOUBLE_CLICK_DRAG << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_DOUBLE_CLICK_DRAG"},
	{(wimp_BUTTON_RADIO             << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_RADIO"            },
	{(wimp_BUTTON_WRITE_CLICK_DRAG  << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_WRITE_CLICK_DRAG" },
	{(wimp_BUTTON_WRITABLE          << wimp_ICON_BUTTON_TYPE_SHIFT), "wimp_BUTTON_WRITABLE"         }
};

static const FLAGS OsColours[] = {
	{os_COLOUR_TRANSPARENT    , "os_COLOUR_TRANSPARENT"    },
	{os_COLOUR_RED            , "os_COLOUR_RED"            },
	{os_COLOUR_GREEN          , "os_COLOUR_GREEN"          },
	{os_COLOUR_BLUE           , "os_COLOUR_BLUE"           },
	{os_COLOUR_CYAN           , "os_COLOUR_CYAN"           },
	{os_COLOUR_MAGENTA        , "os_COLOUR_MAGENTA"        },
	{os_COLOUR_YELLOW         , "os_COLOUR_YELLOW"         },
	{os_COLOUR_WHITE          , "os_COLOUR_WHITE"          },
	{os_COLOUR_VERY_LIGHT_GREY, "os_COLOUR_VERY_LIGHT_GREY"},
	{os_COLOUR_LIGHT_GREY     , "os_COLOUR_LIGHT_GREY"     },
	{os_COLOUR_MID_LIGHT_GREY , "os_COLOUR_MID_LIGHT_GREY" },
	{os_COLOUR_MID_DARK_GREY  , "os_COLOUR_MID_DARK_GREY"  },
	{os_COLOUR_DARK_GREY      , "os_COLOUR_DARK_GREY"      },
	{os_COLOUR_VERY_DARK_GREY , "os_COLOUR_VERY_DARK_GREY" },
	{os_COLOUR_BLACK          , "os_COLOUR_BLACK"          },
	{os_COLOUR_DARK_BLUE      , "os_COLOUR_DARK_BLUE"      },
	{os_COLOUR_LIGHT_YELLOW   , "os_COLOUR_LIGHT_YELLOW"   },
	{os_COLOUR_LIGHT_GREEN    , "os_COLOUR_LIGHT_GREEN"    },
	{os_COLOUR_LIGHT_RED      , "os_COLOUR_LIGHT_RED"      },
	{os_COLOUR_CREAM          , "os_COLOUR_CREAM"          },
	{os_COLOUR_DARK_GREEN     , "os_COLOUR_DARK_GREEN"     },
	{os_COLOUR_ORANGE         , "os_COLOUR_ORANGE"         },
	{os_COLOUR_LIGHT_BLUE     , "os_COLOUR_LIGHT_BLUE"     }
};

static const FLAGS WimpColour[] = {
	{wimp_COLOUR_WHITE          , "wimp_COLOUR_WHITE"          },
	{wimp_COLOUR_VERY_LIGHT_GREY, "wimp_COLOUR_VERY_LIGHT_GREY"},
	{wimp_COLOUR_LIGHT_GREY     , "wimp_COLOUR_LIGHT_GREY"     },
	{wimp_COLOUR_MID_LIGHT_GREY , "wimp_COLOUR_MID_LIGHT_GREY" },
	{wimp_COLOUR_MID_DARK_GREY  , "wimp_COLOUR_MID_DARK_GREY"  },
	{wimp_COLOUR_DARK_GREY      , "wimp_COLOUR_DARK_GREY"      },
	{wimp_COLOUR_VERY_DARK_GREY , "wimp_COLOUR_VERY_DARK_GREY" },
	{wimp_COLOUR_BLACK          , "wimp_COLOUR_BLACK"          },
	{wimp_COLOUR_DARK_BLUE      , "wimp_COLOUR_DARK_BLUE"      },
	{wimp_COLOUR_YELLOW         , "wimp_COLOUR_YELLOW"         },
	{wimp_COLOUR_LIGHT_GREEN    , "wimp_COLOUR_LIGHT_GREEN"    },
	{wimp_COLOUR_RED            , "wimp_COLOUR_RED"            },
	{wimp_COLOUR_CREAM          , "wimp_COLOUR_CREAM"          },
	{wimp_COLOUR_DARK_GREEN     , "wimp_COLOUR_DARK_GREEN"     },
	{wimp_COLOUR_ORANGE         , "wimp_COLOUR_ORANGE"         },
	{wimp_COLOUR_LIGHT_BLUE     , "wimp_COLOUR_LIGHT_BLUE"     },
	{wimp_COLOUR_TRANSPARENT    , "wimp_COLOUR_TRANSPARENT"    }
};

static const FLAGS CmpFlags[] = {
	{toolbox_NULL_COMPONENT, "toolbox_NULL_COMPONENT"},
	{toolbox_WINDOW_FOCUS  , "toolbox_WINDOW_FOCUS"  }
};


static char *find_entry(DATA *data, char *pszIn, const char *pszEntry)
{
	char *p, *pszEnd;
	int cb;
	char ch, ch0;

	ch0 = *pszEntry++;		// it's faster to check first char before calling strncasecmp
	cb = strlen(pszEntry);
	p = pszIn;
	pszEnd = &data->pszIn[data->cbIn] - cb;
	while ((ch = *p++) != '}' && p < pszEnd) {
		if (ch == ':' || ch == '#') {  // skip values and comments
			while (*p++ >= ' ' && p < pszEnd)
				/* */;
		} else if (ch == ch0 && strncasecmp(p, pszEntry, cb) == 0) {
			return p + cb;
		}
	}
	return NULL;
}


static char *parse(DATA *data, char *pszIn, const char *pszEntry)
{
	char *p;

	p = find_entry(data, pszIn, pszEntry);
	if (p == NULL) {
		report(data, pszIn, "Missing entry '%s'", pszEntry);
	}
	return p;
}


bool has_entry(DATA *data, char *pszIn, const char *pszEntry)
{
	return find_entry(data, pszIn, pszEntry) != NULL;
}


static bool add_to_reloc_table(RELOCTABLE *pRelocTable, int nEntry, int nTable)
{
	RELOC *pReloc;
	int nReloc;

	nReloc = pRelocTable->ref++;
	pRelocTable->pReloc[nReloc].offset = nEntry;
	pRelocTable->pReloc[nReloc].type = nTable;

	if (pRelocTable->ref >= (pRelocTable->max - sizeof(RELOC))) {
		nReloc = pRelocTable->max * 3 / 2;
		if ((pReloc = MyAlloc(nReloc * sizeof(RELOC))) == NULL) {
			return false;
		}
		memcpy(pReloc, pRelocTable->pReloc, pRelocTable->max * sizeof(RELOC));
		MyFree(pRelocTable->pReloc);
		pRelocTable->pReloc = pReloc;
		pRelocTable->max = nReloc;
	}
	return true;
}


// may be trailing spaces after closing quote
// may be no quotes at all
// report imbalance
static char *remove_quotes(DATA *data, char *pszEntry)
{
	int cb, cbTerm;
	char ch;

	cbTerm = strlen(pszEntry);
	if (pszEntry[0] == '\"') {
		for (cb = cbTerm - 1; cb > 0; cb--) {
			if ((ch = pszEntry[cb]) == '\"') {
				pszEntry[cbTerm] = ' ';		// keep line numbering correct for report()
				pszEntry[cb] = '\0';
				return pszEntry + 1;
			} else if (ch != ' ') {
				break;						// unmatched quotes
			}
		}
	} else if (pszEntry[cbTerm - 1] != '\"') {
// if there are no quotes, how do we know if there are supposed to be trailing spaces or not?
// on balance probably best to leave them in?
		return pszEntry;
	}
	report(data, pszEntry, "Unmatched quotes '%s'", pszEntry);
	return pszEntry;
}


/*******************************************************************
 Function:      ensure_string_table
 Description:   Make sure that a string table has room for a further
                number of bytes beyond its current reference, keeping
                some headroom, by enlarging the table if necessary.
                The table is zero filled when it is enlarged.
 Parameters:    pTable = the string table to check
                cbNeeded = number of bytes which will be written at
                           the current reference
 Returns:       true if the room is available, false if the memory
                could not be allocated
 ******************************************************************/
static bool ensure_string_table(STRINGTABLE *pTable, int cbNeeded)
{
	char *pstr;
	int cb;

	if (pTable->ref + cbNeeded <= pTable->max - STRINGTABLE_HEADROOM) {
		return true;
	}
	cb = pTable->max * 3 / 2;
	if (cb < pTable->ref + cbNeeded + STRINGTABLE_HEADROOM) {
		cb = pTable->ref + cbNeeded + STRINGTABLE_HEADROOM;
	}
	if ((pstr = MyAlloc(cb)) == NULL) {
		return false;
	}
	memcpy(pstr, pTable->pstr, pTable->max);
	MyFree(pTable->pstr);
	pTable->pstr = pstr;
	pTable->max = cb;
	return true;
}


static bool put_string(DATA *data, char *pszIn, int nOffset, char *object, STRINGLIST *StringList)
{
	STRINGTABLE *pTable;
	int * pInt;
	char *pszEntry, *pszLimit;
	int cbEntry, cbLimit, nTable;

	if (StringList->nTable == iol_STRING) {
		pTable = &data->StringTable;
		nTable = toolbox_RELOCATE_STRING_REFERENCE;
	} else if (StringList->nTable == iol_MSG) {
		pTable = &data->MessageTable;
		nTable = toolbox_RELOCATE_MSG_REFERENCE;
	} else {
		error(data, "Unexpected string table type (%d)", StringList->nTable);
		return false;
	}
	cbEntry = 0;
	if ((pszEntry = parse(data, pszIn, StringList->pszEntry)) != NULL) {
		pszEntry = remove_quotes(data, pszEntry);
		/* Room for the string and its terminator */
		if (!ensure_string_table(pTable, strlen(pszEntry) + 1)) {
			error(data, "Unable to allocate memory for string table");
			return false;
		}
		cbEntry = my_strcpy(&pTable->pstr[pTable->ref], pszEntry);
	}
	cbLimit = 0;
	if (StringList->pszLimit != NULL && (pszLimit = parse(data, pszIn, StringList->pszLimit)) != NULL) {
		if (pszLimit[0] == '*') {
			cbLimit = (cbEntry == 0) ? 0 : (cbEntry + 1);
		} else {
			cbLimit = my_atoi(&pszLimit);
			cbLimit = (cbLimit > 0 && cbLimit <= cbEntry) ? (cbEntry + 1) : cbLimit;
		}
	}
	pInt = (int *) &object[StringList->nEntry];
	*pInt = (cbEntry > 0 || cbLimit > 0) ? pTable->ref : -1;
	add_to_reloc_table(&data->RelocTable, StringList->nEntry + nOffset, nTable);
	if (StringList->pszLimit != NULL) {
		pInt = (int *) &object[StringList->nLimit];
		*pInt = cbLimit;
	}
	if (cbEntry > 0 || cbLimit > 0) {
		pTable->ref += cbEntry + 1;
	}
	return true;
}


static bool put_tstring(DATA *data, char *pszIn, int nOffset, char *object, STRINGLIST *StringList)
{
	STRINGTABLE *pTable;
	int * pInt;
	char *pszEntry, *pszLimit, *pszLimitLine, *pstr = NULL;
	int cbEntry, cbLimit, cbShown;
	bool fNone = false;

	pTable = &data->StringTable;

	/* A template string is terminated with "\r". */
	if ((pszEntry = parse(data, pszIn, StringList->pszEntry)) != NULL) {
		pszEntry = remove_quotes(data, pszEntry);
		/* Room for the string and its "\r" terminator */
		if (!ensure_string_table(pTable, strlen(pszEntry) + 1)) {
			error(data, "Unable to allocate memory for string table");
			return false;
		}
		pstr = &pTable->pstr[pTable->ref];
		cbEntry = my_strcpy(pstr, pszEntry);
		pstr[cbEntry++] = '\r';
	}
	else
		cbEntry = 0;

	/* If the limit/size is 0, then we won't allocate any space for Entry,
           even not its terminating character "\r".  */
	if (StringList->pszLimit != NULL && (pszLimit = parse(data, pszIn, StringList->pszLimit)) != NULL) {
		if (pszLimit[0] == '*') {
			/* The limit is as long as the cbEntry is atm.  */
			cbLimit = cbEntry == 1 ? 0 : cbEntry;
		} else {
			pszLimitLine = pszLimit;
			cbLimit = my_atoi(&pszLimit);
			if (cbLimit == 0 && cbEntry == 1)
				cbEntry = 0;
			else if (cbLimit < cbEntry) {
				/* Only a warning: the output is still valid, so this
				   must not make the conversion fail. */
				cbShown = cbEntry ? cbEntry - 1 : 0;
				if (cbShown > WARNING_STRING_MAX)
					cbShown = WARNING_STRING_MAX;
				report_warning(data, pszLimitLine, "increased size value for %s from %d to %d to fully include string <%.*s%s>", StringList->pszEntry, cbLimit, cbEntry, cbShown, pstr ? pstr : "", (cbShown < cbEntry - 1) ? "..." : "");
				cbLimit = cbEntry;
			}
		}
	}
	else if (StringList->pszLimit == NULL && cbEntry <= 1) {
		/* An empty string with no size (a validation string) is stored
		   as -1, meaning that there is none, which is how template
		   editors write it, rather than as a "\r" string. */
		cbEntry = 0;
		cbLimit = 0;
		fNone = true;
	}
	else
		cbLimit = cbEntry; /* No limit/size, we do NOT optimize string "\r" to a 0 offset.  */

	pInt = (int *) &object[StringList->nEntry];
	*pInt = (cbLimit > 0) ? (pTable->ref - nOffset) : (fNone ? -1 : 0);
	if (StringList->pszLimit != NULL) {
		pInt = (int *) &object[StringList->nLimit];
		*pInt = cbLimit;
	}
	if (cbEntry > 0) {
		/* The buffer is the full stated size, which may be longer than
		   the string; clear the unused part so the output does not hold
		   stale data from earlier objects. */
		if (!ensure_string_table(pTable, cbLimit)) {
			error(data, "Unable to allocate memory for string table");
			return false;
		}
		if (cbLimit > cbEntry)
			memset(&pTable->pstr[pTable->ref + cbEntry], 0, cbLimit - cbEntry);
		pTable->ref += cbLimit;
	}
	return true;
}


static  char *string_from_table(char *pszTable, int ref)
//      ==============================================
{
	static char *pszNull = "";
	char *pstr, *p;
	char ch;

	if (pszTable == NULL || ref < 0) {
		return pszNull;
	}
// modified to handle Template \n terminated strings
//	return &pszTable[ref];
	pstr = p = &pszTable[ref];
	while ((ch = *p++) != '\0' && ch != '\n' && ch != '\r')
		/* */;
	*(p - 1) = '\0';
	return pstr;
}


/*******************************************************************
 Function:      reference_table
 Description:   Find which table a string reference is in, from the
                relocation table of the object being decoded.
 Parameters:    data = conversion state
                pField = the reference within the object body
                nDefault = table to use if there is no entry for it
 Returns:       iol_MSG or iol_STRING
 ******************************************************************/
static int reference_table(const DATA *data, const char *pField, int nDefault)
{
	int n, nOffset;

	if (data->pnRelocs == NULL || pField < data->pszBody || pField >= data->pszBody + data->cbBody) {
		return nDefault;
	}
	nOffset = (int) (pField - data->pszBody);
	for (n = 0; n < data->pnRelocs[0]; n++) {
		/* Note that the kinds are not numbered as iol_MSG and iol_STRING are */
		int nRelocOffset = data->pnRelocs[1 + 2 * n];
		int nKind = data->pnRelocs[2 + 2 * n];

		if (nRelocOffset != nOffset) {
			continue;
		}
		if (nKind == toolbox_RELOCATE_STRING_REFERENCE) {
			return iol_STRING;
		}
		if (nKind == toolbox_RELOCATE_MSG_REFERENCE) {
			return iol_MSG;
		}
	}
	return nDefault;
}


static  void get_string(DATA *data, FILE * hf, char *pszStringTable, char *pszMessageTable, const char *objectP, STRINGLIST *StringList, char *pszIndent)
//      ==============================================================================================================================================
{
const int *pInt;
char *pstr, *qstr, *string_table;
int cbLimit, ref;

/* The relocation table says which table a reference is in, which may not be
   the one this field usually uses */
switch (reference_table(data, objectP + StringList->nEntry, StringList->nTable))
  {
  case iol_STRING:
    string_table = pszStringTable;
    break;
  case iol_MSG:
    string_table = pszMessageTable;
    break;
  default:
    error(data, "Unexpected string table type (%d)", StringList->nTable);
    return;
  }

pInt = (const int *)&objectP[StringList->nEntry];
if ((ref = *pInt) >= 0 && (qstr = string_from_table(string_table, ref)) != NULL)
  pstr = qstr;
else
  pstr = "";

fprintf(hf, "%s\"%s\"\n", StringList->pszEntry, pstr);
if (StringList->pszLimit != NULL)
  {
  pInt = (const int *)&objectP[StringList->nLimit];
  cbLimit = *pInt;
  fputs(pszIndent, hf);
  if (cbLimit > strlen(pstr) + 1)
    fprintf(hf, "%s%d\n", StringList->pszLimit, cbLimit);
  else
    fprintf(hf, "%s*\n", StringList->pszLimit);
  }
}


static  void get_tstring(FILE * hf, char *pszStringTable, const char *objectP, STRINGLIST *StringList, char *pszIndent)
//      =============================================================================================================
{
const int *pInt;
char *pstr, *qstr;
int cbLimit, ref;

pInt = (const int *) &objectP[StringList->nEntry];
pstr = "";
if ((ref = *pInt) >= 0 && (qstr = string_from_table(pszStringTable, ref)) != NULL)
  pstr = qstr;

fprintf(hf, "%s\"%s\"\n", StringList->pszEntry, pstr);
if (StringList->pszLimit != NULL)
  {
  pInt = (const int *) &objectP[StringList->nLimit];
  cbLimit = *pInt;
  fputs(pszIndent, hf);
  if (cbLimit >= strlen(pstr))
    fprintf(hf, "%s%d\n", StringList->pszLimit, cbLimit);
  else if (cbLimit > 0)
    fprintf(hf, "%s*\n", StringList->pszLimit);
  else
    fprintf(hf, "%s\n", StringList->pszLimit);
  }
}


/*******************************************************************
 Function:      next_flag
 Description:   Find the next name in a list of flags separated by '|'
                and white space (spaces, tabs or other control
                characters other than the terminator).
 Parameters:    p = position in the flag list
                pcb = updated with the length of the name found
 Returns:       pointer to the name, or NULL if there are no more
 ******************************************************************/
static char *next_flag(char *p, int *pcb)
{
char *pstr;
unsigned char ch;

while ((ch = (unsigned char) *p) != '\0' && (ch <= ' ' || ch == '|'))
  p++;
if (ch == '\0')
  return NULL;
pstr = p;
while ((ch = (unsigned char) *p) > ' ' && ch != '|')
  p++;
*pcb = p - pstr;
return pstr;
}


static  bits put_flags(DATA *data, char *pstrFlags, FLAGS *pFlags, int nFlags, const char *pszField)
//      ==========================================================================================
{
char *p;
bits f;
int cb;

f = 0;
for (p = pstrFlags; (pstrFlags = next_flag(p, &cb)) != NULL; p = pstrFlags + cb)
  {
  int n;

  for (n = 0; n < nFlags; n++)
    {
    if (strncasecmp(pstrFlags, pFlags[n].pstr, cb) == 0 && strlen(pFlags[n].pstr) == cb)
      {
      f |= pFlags[n].flag;
      break;
      }
    }
  if (n == nFlags)
    {
    if (pstrFlags[0] == '0' && pstrFlags[1] == 'x')
      {
      unsigned int result;
      (void)HexToUInt(data, pstrFlags, cb, &result);
      f |= result;
      }
    else
      report(data, pstrFlags, "Unknown flag '%.*s' in %s", (cb > NAME_SHOWN_MAX) ? NAME_SHOWN_MAX : cb, pstrFlags, pszField);
    }
  }

return f;
}


static  void get_flags(DATA *data, FILE * hf, char *pszFlags, bits fFlags, FLAGS *pFlags, int nFlags)
//      ============================================================================================
{
const char *pszOr;
int cb, n;
char achBuff[1120];		// =32 x 32 character flags

cb = sprintf(achBuff, "%s", pszFlags);
pszOr = "";
for (n = 0; n < nFlags && fFlags != 0; n++)
  {
  if ((fFlags & pFlags[n].flag) == pFlags[n].flag)
    {
    cb += sprintf(&achBuff[cb], "%s%s", pszOr, pFlags[n].pstr);
    pszOr = " | ";
    fFlags &= ~pFlags[n].flag;
    }
  }
if (fFlags != 0)
  cb += sprintf(&achBuff[cb], "%s0x%x", pszOr, fFlags);
achBuff[cb++] = '\n';
fwrite(achBuff, cb, 1, hf);
}


// fInt - value may be a #defined variable or a nunber (hex or decimal)
static int put_enum(DATA *data, char *pstrFlags, const FLAGS *pFlags, int nFlags, bool fInt, const char *pszField)
{
	int n, cb;

	/* Ignore white space around the name */
	while (*pstrFlags != '\0' && (unsigned char) *pstrFlags <= ' ')
		pstrFlags++;
	for (cb = 0; (unsigned char) pstrFlags[cb] > ' '; cb++)
		/* */;

	if (cb > 0) {
		for (n = cb; pstrFlags[n] != '\0'; n++) {
			if ((unsigned char) pstrFlags[n] > ' ' && !fInt) {
				report(data, pstrFlags, "Unexpected text after '%.*s' in %s", (cb > NAME_SHOWN_MAX) ? NAME_SHOWN_MAX : cb, pstrFlags, pszField);
				break;
			}
		}
		for (n = 0; n < nFlags; n++) {
			if (strncmp(pstrFlags, pFlags[n].pstr, cb) == 0 && pFlags[n].pstr[cb] == '\0') {
				return pFlags[n].flag;
			}
		}
		if (fInt) {
			return my_atoi(&pstrFlags);
		}
		report(data, pstrFlags, "Unknown value '%.*s' in %s", (cb > NAME_SHOWN_MAX) ? NAME_SHOWN_MAX : cb, pstrFlags, pszField);
	}

	return 0;
}


// fInt - value may be a #defined variable or a nunber (hex or decimal)
static void get_enum(FILE * hf, const char *pszFlags, int fFlags, const FLAGS *pFlags, int nFlags, bool fInt)
{
	int cb, n;
	char achBuff[64];		// = 32 + 32 character flags

	cb = my_strcpy(achBuff, pszFlags);
	for (n = 0; n < nFlags; n++) {
		if (fFlags == pFlags[n].flag) {
			cb += my_strcpy(&achBuff[cb], pFlags[n].pstr);
			goto get_enum_found;
		}
	}
	if (fInt) {
		cb += sprintf(&achBuff[cb], "&%x", fFlags);
	}

get_enum_found:

	achBuff[cb++] = '\n';
	fwrite(achBuff, cb, 1, hf);
}


static bits put_iflags(DATA *data, char *pstrFlags, const char *pszField)
{
char *p;
bits f;
int cb;

f = 0;
for (p = pstrFlags; (pstrFlags = next_flag(p, &cb)) != NULL; p = pstrFlags + cb)
  {
  const FLAGS *pFlags;
  int n, nFlags;

  pFlags = WimpIconFlags;
  nFlags = ELEMENTS(WimpIconFlags);
  for (n = 0; n < nFlags; n++)
    {
    if (strncasecmp(pstrFlags, pFlags[n].pstr, cb) == 0 && strlen(pFlags[n].pstr) == cb)
      {
      f |= pFlags[n].flag;
      goto put_iflags_next_flag;
      }
    }

  pFlags = WimpIconType;
  nFlags = ELEMENTS(WimpIconType);
  for (n = 0; n < nFlags; n++)
    {
    if (strncasecmp(pstrFlags, pFlags[n].pstr, cb) == 0 && strlen(pFlags[n].pstr) == cb)
      {
      f |= pFlags[n].flag;
      goto put_iflags_next_flag;
      }
    }
  if (pstrFlags[0] == '0' && pstrFlags[1] == 'x')
    {
    unsigned int result;
    (void)HexToUInt(data, pstrFlags, cb, &result);
    f |= result;
    }
  else
    report(data, pstrFlags, "Unknown flag '%.*s' in %s", (cb > NAME_SHOWN_MAX) ? NAME_SHOWN_MAX : cb, pstrFlags, pszField);

put_iflags_next_flag:
  ;
  }

return f;
}


// Output the bits 0xFFF | 0xE00000 and wimp_ICON_BUTTON_TYPE
static  void get_iflags(DATA *data, FILE * hf, char *pszFlags, bits fFlags)
//      ==================================================================
{
const FLAGS *pFlags;
const char *pszOr;
int cb, n, nFlags;
bits fFlagsCur;
char achBuff[1120];		// =32 x 32 character flags

pFlags = WimpIconFlags;
nFlags = ELEMENTS(WimpIconFlags);
cb = sprintf(achBuff, "%s", pszFlags);
pszOr = "";
fFlagsCur = fFlags & (0xFFF | 0xE00000);
for (n = 0; n < nFlags; n++)
  {
  if ((fFlagsCur & pFlags[n].flag) == pFlags[n].flag)
    {
    cb += sprintf(&achBuff[cb], "%s%s", pszOr, pFlags[n].pstr);
    pszOr = " | ";
    fFlagsCur &= ~pFlags[n].flag;
    }
  }
if (fFlagsCur!= 0)
  cb += sprintf(&achBuff[cb], "%s0x%x", pszOr, fFlagsCur & ~wimp_ICON_BUTTON_TYPE);

pFlags = WimpIconType;
nFlags = ELEMENTS(WimpIconType);
fFlagsCur = fFlags & wimp_ICON_BUTTON_TYPE;
for (n = 0; n < nFlags; n++)
  {
  if (fFlagsCur == pFlags[n].flag)
    {
    cb += sprintf(&achBuff[cb], "%s%s", pszOr, pFlags[n].pstr);
    fFlagsCur = 0;
    break;
    }
  }
if (fFlagsCur != 0)
  cb += sprintf(&achBuff[cb], "%s0x%x", pszOr, fFlagsCur);
achBuff[cb++] = '\n';
fwrite(achBuff, cb, 1, hf);
}


static void put_box(DATA *data, char *pstr, os_box * box)
{
	int * pi;
	int n;

	pi = (int *) box;
	for (n = 0; n < 4; n++) {
		pi[n] = Eval(data, &pstr);
		pstr++;
	}
}


static  void get_box(FILE * hf, char *pszBox, const os_box * bbox)
//      =========================================================
{
fprintf(hf, "%s%d,%d,%d,%d\n", pszBox, bbox->x0, bbox->y0, bbox->x1, bbox->y1);
}


static void put_coord(DATA *data, char *pstr, os_coord * coord)
{
	int * pi;
	int n;

	pi = (int *) coord;
	for (n = 0; n < 2; n++) {
		pi[n] = Eval(data, &pstr);
		pstr++;
	}
}


static  void get_coord(FILE * hf, char *pszCoord, const os_coord * coord)
//      ================================================================
{
fprintf(hf, "%s%d,%d\n", pszCoord, coord->x, coord->y);
}


/*******************************************************************
 Function:      put_pstr
 Description:   Store a string from the text in a fixed size field,
                truncating it with a warning if it does not fit.
 Parameters:    data = conversion session
                pstr = field to store the string in
                pszEntry = the string from the text, possibly quoted
                nChars = size of the field: positive if the string may
                         fill it without a terminator, negative if it
                         must be terminated within -nChars bytes (see
                         iol_CHARPTR)
                pszField = name of the field, for messages
 Returns:       none
 ******************************************************************/
static  void put_pstr(DATA *data, char *pstr, char *pszEntry, int nChars, const char *pszField)
//      =========================================================================================
{
int cb, cbMax;
char *pszLine;

pszLine = pszEntry;
pszEntry = remove_quotes(data, pszEntry);
cb = strlen(pszEntry);
/* Most characters the field can hold */
cbMax = (nChars < 0) ? (-nChars - 1) : nChars;
if (cb > cbMax)
  {
  report_warning(data, pszLine, "%s is longer than %d characters, so was truncated to '%.*s'", pszField, cbMax, cbMax, pszEntry);
  cb = cbMax;
  }
if (nChars > 0 && cb == nChars)
  memcpy(pstr, pszEntry, cb);
else if (data->nFiletypeOut == osfile_TYPE_TEMPLATE)
  {
  /* Template strings end at any control character, and with '\r' */
  int n;
  for (n = 0; n < cb && (unsigned char) pszEntry[n] >= ' '; n++)
    pstr[n] = pszEntry[n];
  pstr[n] = '\r';
  }
else
  {
  memcpy(pstr, pszEntry, cb);
  pstr[cb] = '\0';
  }
}


static  void get_pstr(DATA *data, FILE * hf, char *pszEntry, const char *objectP, int nEntry, int nChars)
//      ================================================================================================
{
char *pszBuff;

pszBuff = NULL;
if (nChars == 0)
  fprintf(hf, "%s\"%s\"\n", pszEntry, string_from_table((char * /* yucky; any better solution ? */)objectP, nEntry));
else
  {
  /* A terminated field holds at most -nChars - 1 characters */
  if (nChars < 0)
    nChars = -nChars - 1;
  if ((pszBuff = MyAlloc(nChars + 1)) == NULL)
    error(data, "Not enough memory to get %s", pszEntry);
  else
    {
    /* my_strncpy0d copies at most one less than its limit */
    my_strncpy0d(pszBuff, &objectP[nEntry], nChars + 1);
    fprintf(hf, "%s\"%s\"\n", pszEntry, pszBuff);
    MyFree(pszBuff);
    }
  }
}


void put_objects(DATA *data, char *pszIn, int nOffset, char *Object, const OBJECTLIST *ObjectList, int nObjects)
{
bits *pBits;
int * pInt;
uint16_t *pShort;
uint8_t *pByte;
char *pszEntry;
int n;

for (n = 0; n < nObjects; n++, ObjectList++)
  {
  switch (ObjectList->nTable)
    {
    case iol_MSG:
    case iol_STRING:
      put_string(data, pszIn, nOffset, Object, (STRINGLIST *)ObjectList);
      break;
    case iol_TSTRING:
      put_tstring(data, pszIn, nOffset, Object, (STRINGLIST *)ObjectList);
      break;
    case iol_OBJECT:
      add_to_reloc_table(&data->RelocTable, ObjectList->nEntry, toolbox_RELOCATE_OBJECT_OFFSET);
      break;
    default:
      if ((pszEntry = parse(data, pszIn, ObjectList->pszEntry)) != NULL)
        {
        switch (ObjectList->nTable)
          {
          case iol_FLAGS:
            pBits = (bits *) &Object[ObjectList->nEntry];
            *pBits = put_flags(data, pszEntry, (FLAGS *) ObjectList->pData, ObjectList->nData, ObjectList->pszEntry);
            break;
          case iol_IFLAGS:
            pBits = (bits *) &Object[ObjectList->nEntry];
            *pBits = put_iflags(data, pszEntry, ObjectList->pszEntry);
            break;
          case iol_BFLAGS:
            pByte = (uint8_t *) &Object[ObjectList->nEntry];
            *pByte = (uint8_t) put_flags(data, pszEntry, (FLAGS *) ObjectList->pData, ObjectList->nData, ObjectList->pszEntry);
            break;
          case iol_ENUM:
            pInt = (int *) &Object[ObjectList->nEntry];
            *pInt = put_enum(data, pszEntry, (FLAGS *) ObjectList->pData, ObjectList->nData, false, ObjectList->pszEntry);
            break;
          case iol_CMP:
            pInt = (int *) &Object[ObjectList->nEntry];
            *pInt = put_enum(data, pszEntry, CmpFlags, ELEMENTS(CmpFlags), true, ObjectList->pszEntry);
            break;
          case iol_OSCOL:
            pInt = (int *) &Object[ObjectList->nEntry];
            *pInt = put_enum(data, pszEntry, OsColours, ELEMENTS(OsColours), false, ObjectList->pszEntry);
            break;
          case iol_BOX:
            put_box(data, pszEntry, (os_box *) &Object[ObjectList->nEntry]);
            break;
          case iol_BITS:
            pBits = (bits *) &Object[ObjectList->nEntry];
            if (*pszEntry < ' ')
              *pBits = (ObjectList->nData == bits_ACTION) ? ~0 : 0;
            else
              *pBits = (ObjectList->nData == bits_EVAL) ? Eval(data, &pszEntry) : my_atoi(&pszEntry);
            break;
          case iol_INT:
            pInt = (int *) &Object[ObjectList->nEntry];
            *pInt = my_atoi(&pszEntry);
            break;
          case iol_SHORT:
            pShort = (uint16_t *) &Object[ObjectList->nEntry];
            *pShort = (uint16_t) my_atoi(&pszEntry);
            break;
          case iol_BYTE:
            pByte = (uint8_t *) &Object[ObjectList->nEntry];
            *pByte = (uint8_t) my_atoi(&pszEntry);
            break;
          case iol_COORD:
            put_coord(data, pszEntry, (os_coord *) &Object[ObjectList->nEntry]);
            break;
          case iol_SPRITE:
            pBits = (bits *) &Object[ObjectList->nEntry];
            *pBits = my_atoi(&pszEntry);
            add_to_reloc_table(&data->RelocTable, ObjectList->nEntry, toolbox_RELOCATE_SPRITE_AREA_REFERENCE);
            break;
          case iol_CHARPTR:
            put_pstr(data, &Object[ObjectList->nEntry], pszEntry, ObjectList->nData, ObjectList->pszEntry);
            break;
          case iol_ESG:
            pBits = (bits *) &Object[ObjectList->nEntry];
            *pBits |= (my_atoi(&pszEntry) << wimp_ICON_ESG_SHIFT);
            break;
          case iol_WCOL:
            pByte = (uint8_t *) &Object[ObjectList->nEntry];
            *pByte = (uint8_t) put_enum(data, pszEntry, WimpColour, ELEMENTS(WimpColour), false, ObjectList->pszEntry);
            break;
          case iol_BCOLS:
            pBits = (bits *) &Object[ObjectList->nEntry];
            *pBits |= put_enum(data, pszEntry, WimpColour, ELEMENTS(WimpColour), false, ObjectList->pszEntry) << wimp_ICON_FG_COLOUR_SHIFT;
            if ((pszEntry = parse(data, pszIn, ObjectList->pData)) != NULL)
              *pBits |= put_enum(data, pszEntry, WimpColour, ELEMENTS(WimpColour), false, (const char *) ObjectList->pData) << wimp_ICON_BG_COLOUR_SHIFT;
            break;
          default:
            error(data, "Unknown iol_ value (%d)", ObjectList->nTable);
            break;
          }
        }
      break;
    }
  }
}


/* Most flag and enumeration tables described in one skeleton */
#define DESCRIBE_TABLES_MAX 128

/* Tables already described, in the order they were first used, so each
   is written once and then referred to by its number */
static const FLAGS *DescribedTables[DESCRIBE_TABLES_MAX];
static int nDescribedTables;


/*******************************************************************
 Function:      describe_table
 Description:   Write the '#@ values' and '#@ value' lines for a flag
                or enumeration table, the first time it is used.
 Parameters:    hf = file to write to
                pszIndent = indent for the lines
                pFlags = the table
                nFlags = number of entries in the table
                pszKind = "flags" or "enum"
 Returns:       number of the table, for '#@ field ... values=<n>'
 ******************************************************************/
static int describe_table(FILE *hf, const char *pszIndent, const FLAGS *pFlags, int nFlags, const char *pszKind)
{
int n;

for (n = 0; n < nDescribedTables; n++)
  {
  if (DescribedTables[n] == pFlags)
    return n + 1;
  }
if (nDescribedTables == DESCRIBE_TABLES_MAX)
  return 0;
DescribedTables[nDescribedTables++] = pFlags;
fprintf(hf, "%s#@ values %d kind=%s\n", pszIndent, nDescribedTables, pszKind);
for (n = 0; n < nFlags; n++)
  fprintf(hf, "%s#@ value %d 0x%x %s\n", pszIndent, nDescribedTables, (unsigned int) pFlags[n].flag, pFlags[n].pstr);
return nDescribedTables;
}


void describe_variant(FILE *hf, const char *pszIndent, const char *pszName, const char *pszWhen)
{
fprintf(hf, "%s#@ variant %s when=%s\n", pszIndent, pszName, pszWhen);
}


void describe_field(FILE *hf, const char *pszIndent, const OBJECTLIST *ObjectList)
{
const char *pszName = ObjectList->pszEntry;
int nValues, nButtons;

switch (ObjectList->nTable)
  {
  case iol_MSG:
  case iol_STRING:
  case iol_TSTRING:
    fprintf(hf, "%s#@ field %s type=%s", pszIndent, pszName,
            (ObjectList->nTable == iol_MSG) ? "message" : (ObjectList->nTable == iol_STRING) ? "string" : "template-string");
    if (((const STRINGLIST *) ObjectList)->pszLimit != NULL)
      fprintf(hf, " limit=%s", ((const STRINGLIST *) ObjectList)->pszLimit);
    fputs("\n", hf);
    break;
  case iol_FLAGS:
  case iol_BFLAGS:
    nValues = describe_table(hf, pszIndent, (const FLAGS *) ObjectList->pData, ObjectList->nData, "flags");
    fprintf(hf, "%s#@ field %s type=flags bits=%d values=%d\n", pszIndent, pszName, (ObjectList->nTable == iol_FLAGS) ? 32 : 8, nValues);
    break;
  case iol_IFLAGS:
    nValues = describe_table(hf, pszIndent, WimpIconFlags, ELEMENTS(WimpIconFlags), "flags");
    nButtons = describe_table(hf, pszIndent, WimpIconType, ELEMENTS(WimpIconType), "enum");
    fprintf(hf, "%s#@ field %s type=icon-flags values=%d buttons=%d\n", pszIndent, pszName, nValues, nButtons);
    break;
  case iol_ENUM:
    nValues = describe_table(hf, pszIndent, (const FLAGS *) ObjectList->pData, ObjectList->nData, "enum");
    fprintf(hf, "%s#@ field %s type=enum values=%d\n", pszIndent, pszName, nValues);
    break;
  case iol_CMP:
    nValues = describe_table(hf, pszIndent, CmpFlags, ELEMENTS(CmpFlags), "enum");
    fprintf(hf, "%s#@ field %s type=component values=%d\n", pszIndent, pszName, nValues);
    break;
  case iol_OSCOL:
    nValues = describe_table(hf, pszIndent, OsColours, ELEMENTS(OsColours), "enum");
    fprintf(hf, "%s#@ field %s type=os-colour values=%d\n", pszIndent, pszName, nValues);
    break;
  case iol_WCOL:
  case iol_BCOLS:
    nValues = describe_table(hf, pszIndent, WimpColour, ELEMENTS(WimpColour), "enum");
    fprintf(hf, "%s#@ field %s type=wimp-colour values=%d\n", pszIndent, pszName, nValues);
    if (ObjectList->nTable == iol_BCOLS)
      fprintf(hf, "%s#@ field %s type=wimp-colour values=%d\n", pszIndent, (const char *) ObjectList->pData, nValues);
    break;
  case iol_BOX:
    fprintf(hf, "%s#@ field %s type=box\n", pszIndent, pszName);
    break;
  case iol_COORD:
    fprintf(hf, "%s#@ field %s type=coord\n", pszIndent, pszName);
    break;
  case iol_BITS:
    fprintf(hf, "%s#@ field %s type=%s\n", pszIndent, pszName,
            (ObjectList->nData == bits_ACTION) ? "action" : (ObjectList->nData == bits_EVAL) ? "expression" : "bits");
    break;
  case iol_INT:
    fprintf(hf, "%s#@ field %s type=int\n", pszIndent, pszName);
    break;
  case iol_SHORT:
    fprintf(hf, "%s#@ field %s type=short\n", pszIndent, pszName);
    break;
  case iol_BYTE:
    fprintf(hf, "%s#@ field %s type=byte\n", pszIndent, pszName);
    break;
  case iol_SPRITE:
    fprintf(hf, "%s#@ field %s type=sprite-area\n", pszIndent, pszName);
    break;
  case iol_CHARPTR:
    fprintf(hf, "%s#@ field %s type=fixed-string size=%d%s\n", pszIndent, pszName,
            (ObjectList->nData < 0) ? -ObjectList->nData - 1 : ObjectList->nData,
            (ObjectList->nData < 0) ? " terminated" : "");
    break;
  case iol_ESG:
    fprintf(hf, "%s#@ field %s type=esg\n", pszIndent, pszName);
    break;
  }
}


void get_objects(DATA *data, FILE * hf, char *pszStringTable, char *pszMessageTable, const char *objectP, const OBJECTLIST *ObjectList, int nObjects, int nIndent, int cbObject)
{
char *pszIndent;
int i, n;
bool fTruncated = false;

pszIndent = (nIndent == 1) ? "  " : (nIndent == 2) ? "    " : "";
for (n = 0; n < nObjects; n++, ++ObjectList)
  {
  if (ObjectList->nTable != iol_OBJECT)
    { // do nothing for res2text

    /* cbObject is how many bytes this particular instance actually has (eg. a
       gadget's class_no_and_size word). RISC OS Toolbox structures grow new
       trailing fields across module versions, and a shorter/older instance is
       entirely valid - but the missing bytes are NOT reliably zero, and what
       their absence *means* is decided by the owning module, not by us. For
       example ToolAction's own toolaction_add() (ToolAction/c/toolact) makes
       an older gadget's adjust click behave exactly like click_action, and
       drops the fade/adjust-show features outright, rather than treating them
       as zero/unset (see ToolActionObjectListV0Extra in _Gadgets.c). So the
       only safe *generic* behaviour when a field lies beyond what was really
       stored is to say so and stop - not invent a value for it. */
    if (ObjectList->nEntry >= cbObject)
      {
      if (!fTruncated)
        {
        error(data, "'%s' is beyond the stored size of this object (%d bytes) - this is an older/shorter version of the structure that isn't specifically handled here, so remaining fields are omitted rather than guessed", ObjectList->pszEntry, cbObject);
        fTruncated = true;
        }
      continue;
      }

    fputs(pszIndent, hf);
    switch (ObjectList->nTable)
      {
      case iol_MSG:
      case iol_STRING:
        get_string(data, hf, pszStringTable, pszMessageTable, objectP, (STRINGLIST *)ObjectList, pszIndent);
        break;
      case iol_TSTRING:
        get_tstring(hf, pszStringTable, objectP, (STRINGLIST *)ObjectList, pszIndent);
        break;
      case iol_FLAGS:
        {
        const bits *pBits = (const bits *)&objectP[ObjectList->nEntry];
        get_flags(data, hf, ObjectList->pszEntry, *pBits, (FLAGS *) ObjectList->pData, ObjectList->nData);
        break;
        }
      case iol_IFLAGS:
        {
        const bits *pBits = (const bits *)&objectP[ObjectList->nEntry];
        get_iflags(data, hf, ObjectList->pszEntry, *pBits);
        break;
        }
      case iol_BFLAGS:
        {
        const unsigned char *pByte = (const unsigned char *)&objectP[ObjectList->nEntry];
        get_flags(data, hf, ObjectList->pszEntry, *pByte, (FLAGS *) ObjectList->pData, ObjectList->nData);
        break;
        }
      case iol_ENUM:
        {
        const int *pInt = (const int *)&objectP[ObjectList->nEntry];
        get_enum(hf, ObjectList->pszEntry, *pInt, (FLAGS *) ObjectList->pData, ObjectList->nData, false);
        break;
        }
      case iol_CMP:
        {
        const int *pInt = (const int *)&objectP[ObjectList->nEntry];
        get_enum(hf, ObjectList->pszEntry, *pInt, CmpFlags, ELEMENTS(CmpFlags), true);
        break;
        }
      case iol_OSCOL:
        {
        const int *pInt = (const int *)&objectP[ObjectList->nEntry];
        get_enum(hf, ObjectList->pszEntry, *pInt, OsColours, ELEMENTS(OsColours), false);
        break;
        }
      case iol_BOX:
        get_box(hf, ObjectList->pszEntry, (const os_box *) &objectP[ObjectList->nEntry]);
        break;
      case iol_BITS:
        {
        const bits *pBits = (const bits *)&objectP[ObjectList->nEntry];
        if (*pBits == ~0 && ObjectList->nData == bits_ACTION)
          fprintf(hf, "%s\n", ObjectList->pszEntry);
        else
          fprintf(hf, "%s&%x\n", ObjectList->pszEntry, *pBits);
        break;
        }
      case iol_INT:
        {
        const int *pInt = (const int *)&objectP[ObjectList->nEntry];
        fprintf(hf, "%s%d\n", ObjectList->pszEntry, *pInt);
        break;
        }
      case iol_SHORT:
        {
        const short *pShort = (const short *)&objectP[ObjectList->nEntry];
        fprintf(hf, "%s%d\n", ObjectList->pszEntry, (int) *pShort);
        break;
        }
      case iol_BYTE:
        {
        const unsigned char *pByte = (const unsigned char *)&objectP[ObjectList->nEntry];
        fprintf(hf, "%s%d\n", ObjectList->pszEntry, (bits) *pByte);
        break;
        }
      case iol_COORD:
        get_coord(hf, ObjectList->pszEntry, (const os_coord *)&objectP[ObjectList->nEntry]);
        break;
      case iol_SPRITE:
        {
        const bits *pBits = (const bits *)&objectP[ObjectList->nEntry];
        fprintf(hf, "%s&%x\n", ObjectList->pszEntry, *pBits);
        break;
        }
      case iol_CHARPTR:
        get_pstr(data, hf, ObjectList->pszEntry, objectP, ObjectList->nEntry, ObjectList->nData);
        break;
      case iol_ESG:
        {
        const bits *pBits = (const bits *)&objectP[ObjectList->nEntry];
        fprintf(hf, "%s%d\n", ObjectList->pszEntry, (*pBits & wimp_ICON_ESG) >> wimp_ICON_ESG_SHIFT);
        break;
        }
      case iol_WCOL:
        {
        const unsigned char *pByte = (const unsigned char *)&objectP[ObjectList->nEntry];
        get_enum(hf, ObjectList->pszEntry, *pByte, WimpColour, ELEMENTS(WimpColour), false);
        break;
        }
      case iol_BCOLS:
        {
        const bits *pBits = (const bits *)&objectP[ObjectList->nEntry];
        i = (*pBits & wimp_ICON_FG_COLOUR) >> wimp_ICON_FG_COLOUR_SHIFT;
        get_enum(hf, ObjectList->pszEntry, i, WimpColour, ELEMENTS(WimpColour), false);
        fputs(pszIndent, hf);
        i = (*pBits & wimp_ICON_BG_COLOUR) >> wimp_ICON_BG_COLOUR_SHIFT;
        get_enum(hf, ObjectList->pData, i, WimpColour, ELEMENTS(WimpColour), false);
        break;
        }
      default:
        error(data, "Unknown iol_ value (%d)", ObjectList->nTable);
        break;
      }
    if (data->fDescribe)
      describe_field(hf, pszIndent, ObjectList);
    }
  }
}


#define min(a,b) ((a)<(b)?(a):(b))
// Iconbar {
// returns "Iconbar\0" and sets pszIn to byte after '{'
char *next_object(char ** pszIn, char *pszEnd)
{
	char *p, *q;
	int cb;
	char ch;
	static char achObject[48];

	p = *pszIn;
	if (p >= pszEnd) {
		return NULL;
	}
	while ((ch = *p++) != '{') {
		if (ch == '}' || p >= pszEnd) {
			return NULL;
		}
	}
// p points to char *after* the brace
	*pszIn = p--;
	while (*(p - 1) <= ' ')
		p--;	// skip trailing spaces
	*p = '\0';
	q = p;
	while (*(q - 1) > ' ')
		q--;		// find start of name to return
	cb = min((int) (p - q), sizeof(achObject) - 1);
	memcpy(achObject, q, cb);
	achObject[cb] = '\0';
	*p = ' ';
	return &achObject[0];
}


char *object_end(DATA *data, char *pszIn, char *pszEnd)
{
	char *p;
	int nDepth;
	char ch;

	nDepth = 1;
	p = pszIn;
	while (nDepth > 0) {
		if ((ch = *p++) == ':' || ch == '#') {  // skip values and comments
			while (*p++ >= ' ') {
				if (p >= pszEnd) {
					report(data, pszIn, "Missing brace }");
					return NULL;
				}
			}
			/* The value or comment may have been the last line */
			if (p >= pszEnd) {
				report(data, pszIn, "Missing brace }");
				return NULL;
			}
		} else {
			if (ch == '{') {
				nDepth++;
			} else if (ch == '}') {
				nDepth--;
			}
			/* A closing brace may be the last character of the file */
			if (nDepth > 0 && p >= pszEnd) {
				report(data, pszIn, "Missing brace }");
				return NULL;
			}
		}
	}
	return p;
}


void object_text2resource(DATA *data, FILE * hf, char *pszIn, char *pszOut, const CLASSES *pClass)
{
	toolbox_relocatable_object_base * object;
	int * pReloc;
	char *strings;
	int cb, ref;

	object = (toolbox_relocatable_object_base *) pszOut;
	object->rf_obj.class_no = pClass->class_no;
	put_objects(data, pszIn, 0, (char *) &object->rf_obj, ObjectHeaderList, ELEMENTS(ObjectHeaderList));
	object->rf_obj.body_size = pClass->t2o(data, pszIn, object);

	strings = (char *) (object + 1) + object->rf_obj.body_size;
	if ((ref = data->StringTable.ref) == 0) {
		object->string_table_offset = -1;
	} else {
		object->string_table_offset = (int) ((char *) strings - (char *) object);
		memcpy(strings, data->StringTable.pstr, ref);
		strings += ALIGN(ref);
	}
	if ((ref = data->MessageTable.ref) == 0) {
		object->message_table_offset = -1;
	} else {
		object->message_table_offset = (int) ((char *) strings - (char *) object);
		memcpy(strings, data->MessageTable.pstr, ref);
		strings += ALIGN(ref);
	}
	if (data->RelocTable.ref == 0) {
		object->relocation_table_offset = -1;
	} else {
		object->relocation_table_offset = (int) ((char *) strings - (char *) object);
		pReloc = (int *) strings;
		*pReloc++ = data->RelocTable.ref;
		cb = data->RelocTable.ref * sizeof(RELOC);
		memcpy(pReloc, data->RelocTable.pReloc, cb);
		strings = (char *) pReloc;
		strings += cb;
	}

	object->rf_obj.size = object->relocation_table_offset - (sizeof(toolbox_relocatable_object_base) - sizeof(object->rf_obj));
	object->rf_obj.header_size = sizeof(object->rf_obj);
	cb = (int) ((char *) strings - (char *) object);
	fwrite(pszOut, cb, 1, hf);
	memset(pszOut, 0, cb);
}


void object_resource2text(DATA *data, FILE * hf, toolbox_relocatable_object_base * object, object2text o2t)
{
	char *pszStringTable, *pszMessageTable;

	pszStringTable = pszMessageTable = NULL;
	if (object->string_table_offset != -1) {
		pszStringTable = ((char *) object) + object->string_table_offset;
	}
	if (object->message_table_offset != -1) {
		pszMessageTable = ((char *) object) + object->message_table_offset;
	}

	data->pszBody = (const char *) (&object->rf_obj + 1);
	data->cbBody = object->rf_obj.body_size;
	data->pnRelocs = NULL;
	if (object->relocation_table_offset != -1) {
		data->pnRelocs = (const int *) (((char *) object) + object->relocation_table_offset);
	}

	get_objects(data, hf, pszStringTable, pszMessageTable, (const char *)&object->rf_obj, ObjectHeaderList, ELEMENTS(ObjectHeaderList), 1, sizeof(toolbox_resource_file_object_base));
	o2t(data, hf, (toolbox_resource_file_object_base *) &object->rf_obj, pszStringTable, pszMessageTable, object->rf_obj.body_size);
	data->pnRelocs = NULL;
}
