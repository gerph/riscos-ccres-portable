/* _Generic.h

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

#ifndef GENERIC_HEADER_INCLUDED
#define GENERIC_HEADER_INCLUDED

#include <stdio.h>

#include "ccres.h"

/*******************************************************************
 Function:      generic_t2g
 Description:   Convert the body of a generic_object, which describes
                an object of a class that has no layout of its own
                here. The class number is taken from the text, and each
                part of the body is given by its kind and offset.
 Parameters:    data = conversion state
                pszIn = start of the block's contents
                object = object to fill in
 Returns:       size of the body in bytes
 ******************************************************************/
int generic_t2g(DATA *data, char *pszIn, toolbox_relocatable_object_base *object);

/*******************************************************************
 Function:      generic_g2t
 Description:   Write the class number and body of an object whose class
                has no layout of its own here, using its relocation
                table to tell references from plain words.
 Parameters:    data = conversion state
                hf = file to write to
                object = the object to describe
                pszStringTable = its string table, or NULL
                pszMessageTable = its message table, or NULL
                cbObject = size of its body in bytes
 Returns:       none
 ******************************************************************/
void generic_g2t(DATA *data, FILE *hf, toolbox_resource_file_object_base *object, char *pszStringTable, char *pszMessageTable, int cbObject);

#endif
