/*
 * dialogs.h
 * 
 * Copyright 2013-2021 AmatCoder
 * 
 * This file is part of Mednaffe.
 * 
 * Mednaffe is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 * 
 * Mednaffe is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with Mednaffe; if not, see <http://www.gnu.org/licenses/>.
 *
 *  
 */


#ifndef __DIALOGS_H__
#define __DIALOGS_H__

#include <gtk/gtk.h>

G_BEGIN_DECLS

gchar* select_path (GtkWidget* parent, gboolean is_folder);

/* On macOS, give a GtkDialog a native title bar instead of the
 * client-side header bar GTK puts on dialogs. The header bar forces
 * an RGBA visual, which makes the Quartz backend create a
 * non-opaque NSWindow and leaves the native title-bar surface
 * transparent (traffic lights and title float over the window
 * behind). Dropping the titlebar child and forcing the system
 * visual before the window is realized restores an opaque title
 * bar. No-op on other platforms. */
void macos_native_titlebar (GtkWindow* window);

G_END_DECLS

#endif
