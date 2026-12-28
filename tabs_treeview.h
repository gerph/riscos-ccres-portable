/* Tabs / TreeView

   Copyright (c) 2004-2007 John Tytgat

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

#ifndef TABS_TREEVIEW_HEADER_INCLUDED
#define TABS_TREEVIEW_HEADER_INCLUDED

/* Based on Tabs.h and TreeView.h headers written by Rik Griffin
   dated Nov 2004, release 0.08. */

#include <stdint.h>
#include <oslib/gadget.h>

/* Tabs */

#define class_TABS				((toolbox_class)0x402c)

#define tabs_ALLOW_SCROLL_ARROWS		((gadget_flags)0x01)

typedef struct tabs_object tabs_object;
struct tabs_object
  {  gadget_OBJECT_MEMBERS
     wimp_colour foreground;
     uint8_t unused1[3];
     wimp_colour background;
     uint8_t unused2[3];
     toolbox_msg_reference text;
  };

/* Hyperlink (HyperLinkGadget module) */

#define class_HYPERLINK				((toolbox_class)0x4048)

#define hyperlink_NO_DISPATCH			((gadget_flags)0x01)
#define hyperlink_JUSTIFY_CENTRE		((gadget_flags)0x02)
#define hyperlink_JUSTIFY_RIGHT			((gadget_flags)0x04)

/* A colour of -1 means the gadget's default */
#define hyperlink_COLOUR_DEFAULT		(-1)

typedef struct hyperlink_object hyperlink_object;
struct hyperlink_object
  {  gadget_OBJECT_MEMBERS
     toolbox_msg_reference text;
     int text_limit;
     toolbox_string_reference uri;
     int uri_limit;
     int event;
     int colour;
     int followed_colour;
  };

/* TreeView */

#define class_TREE_VIEW				((toolbox_class)0x4028)

#define treeview_ALLOW_VSCROLL			((gadget_flags)(1u<<0))
#define treeview_ALLOW_HSCROLL			((gadget_flags)(1u<<1))
#define treeview_AUTO_UPDATE			((gadget_flags)(1u<<2))
#define treeview_SHOW_CURRENT_NODE		((gadget_flags)(1u<<3))
#define treeview_PLOT_LINES			((gadget_flags)(1u<<4))

#define treeview_ALLOW_SELECTION		((gadget_flags)(1u<<5))
#define treeview_NOTIFY_SELECTION		((gadget_flags)(1u<<6))
#define treeview_SELECT_CHILDREN		((gadget_flags)(1u<<7))

#define treeview_ALLOW_EXPAND			((gadget_flags)(1u<<8))
#define treeview_NOTIFY_EXPANSION		((gadget_flags)(1u<<9))
#define treeview_EXPAND_BY_DEFAULT		((gadget_flags)(1u<<10))

#define treeview_ALLOW_RENAME			((gadget_flags)(1u<<11))
#define treeview_NOTIFY_RENAME			((gadget_flags)(1u<<12))

#define treeview_ALLOW_DRAGS			((gadget_flags)(1u<<13))
#define treeview_NOTIFY_DRAGEND			((gadget_flags)(1u<<14))

#define treeview_ALL_EVENTS			((gadget_flags)(1u<<15))

typedef struct treeview_object treeview_object;
struct treeview_object
  {  gadget_OBJECT_MEMBERS
     wimp_colour foreground;
     uint8_t unused1[3];
     wimp_colour background;
     uint8_t unused2[3];
  };

/* The layouts above and below differ in size or in the version field, which
   is the top byte of the first word after the gadget header:
     - treeview_object:    two words; the original form (44 bytes)
     - treeview_object_v0: four words, version 0 (52 bytes)
     - treeview_object_v1: four words, version 1 (52 bytes); TreeView 0.17
                           and later
 */
typedef struct treeview_object_v0 treeview_object_v0;
struct treeview_object_v0
  {  gadget_OBJECT_MEMBERS
     wimp_colour foreground;
     uint8_t unused1[3];
     wimp_colour background;
     uint8_t unused2[3];
     wimp_colour line_colour;
     uint8_t unused3[3];
     int vertical_spacing;
  };

typedef struct treeview_object_v1 treeview_object_v1;
struct treeview_object_v1
  {  gadget_OBJECT_MEMBERS
     bits colours; /* see treeview_COLOURS_* */
     int vertical_spacing;
     int horizontal_spacing;
     bits reserved;
  };

#define treeview_COLOURS_FOREGROUND_SHIFT	0
#define treeview_COLOURS_BACKGROUND_SHIFT	4
#define treeview_COLOURS_LINE_SHIFT		8
#define treeview_COLOURS_VERSION_SHIFT		24
#define treeview_COLOUR_MASK			0xfu

#endif
