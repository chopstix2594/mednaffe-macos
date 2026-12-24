/*
 * mednaffe.c
 *
 * Copyright 2013-2024 AmatCoder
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


#include "mainwindow.h"

#ifdef __APPLE__
#include <objc/runtime.h>
#include <objc/message.h>

/* AppKit symbols used without including the (Objective-C-only) AppKit
   headers: both are plain pointer globals in the Cocoa framework. */
extern id NSApplicationDidBecomeActiveNotification;
extern id NSApp;
#endif


typedef struct _MednaffeApp MednaffeApp;
typedef struct _MednaffeAppClass MednaffeAppClass;

struct _MednaffeApp {
  GtkApplication parent_instance;
  /* The single main window, or NULL once it is destroyed. Held
   * weakly so closing it (which, on macOS, only hides it) does not
   * drop the pointer, while a real destruction clears it. */
  MainWindow* main_window;
};

struct _MednaffeAppClass {
  GtkApplicationClass parent_class;
};


G_DEFINE_TYPE (MednaffeApp, mednaffe_app, GTK_TYPE_APPLICATION);

#ifdef __APPLE__
/* The single MednaffeApp instance, for use from Objective-C callbacks. */
static MednaffeApp* mednaffe_app_self = NULL;

static void
mednaffe_app_present_main_window (void)
{
  if (mednaffe_app_self != NULL && mednaffe_app_self->main_window != NULL)
    gtk_window_present ((GtkWindow*) mednaffe_app_self->main_window);
}

/* GTK 3.24's Quartz delegate has no reopen handling, so a Dock click
 * on a running app with a hidden window only activates the app and
 * never re-presents the window. Re-present it whenever the app
 * becomes active. */
static void
mednaffe_app_did_become_active (id observer,
                                SEL _cmd,
                                id notification)
{
  (void) observer;
  (void) _cmd;
  (void) notification;

  mednaffe_app_present_main_window ();
}

static void
mednaffe_app_register_activation_observer (void)
{
  static gboolean registered = FALSE;

  if (registered)
    return;
  registered = TRUE;

  Class cls = objc_allocateClassPair (objc_getClass ("NSObject"),
                                      "MednaffeActivationObserver", 0);
  if (cls == NULL)
    return;

  class_addMethod (cls, sel_registerName ("mednaffeDidBecomeActive:"),
                   (IMP) mednaffe_app_did_become_active, "v@:@");
  objc_registerClassPair (cls);

  id observer = ((id (*)(id, SEL)) objc_msgSend) ((id) cls,
                                                  sel_registerName ("alloc"));
  observer = ((id (*)(id, SEL)) objc_msgSend) (observer,
                                               sel_registerName ("init"));

  id center = ((id (*)(id, SEL)) objc_msgSend) ((id) objc_getClass ("NSNotificationCenter"),
                                                sel_registerName ("defaultCenter"));
  ((void (*)(id, SEL, id, SEL, id, id)) objc_msgSend)
      (center, sel_registerName ("addObserver:selector:name:object:"),
       observer, sel_registerName ("mednaffeDidBecomeActive:"),
       NSApplicationDidBecomeActiveNotification, NULL);
}

/* Finder double-clicks (re-launching an already-running app) do go
 * through the delegate's reopen hook; install one at runtime so they
 * re-present the window too. */
static BOOL
mednaffe_app_should_handle_reopen (id delegate,
                                   SEL _cmd,
                                   BOOL has_visible_windows,
                                   BOOL reopen_default)
{
  (void) delegate;
  (void) _cmd;
  (void) has_visible_windows;
  (void) reopen_default;

  mednaffe_app_present_main_window ();
  return YES;
}

static void
mednaffe_app_install_reopen_delegate (void)
{
  static gboolean installed = FALSE;

  if (installed)
    return;
  installed = TRUE;

  id delegate = ((id (*)(id, SEL)) objc_msgSend) (NSApp,
                                                  sel_registerName ("delegate"));
  if (delegate == NULL)
    return;

  class_addMethod (object_getClass (delegate),
                   sel_registerName ("applicationShouldHandleReopen:hasVisibleWindows:"),
                   (IMP) mednaffe_app_should_handle_reopen, "B@:BB");
}
/* Cmd-Q never reaches GTK's accelerator dispatch: AppKit intercepts
 * it and calls the delegate's applicationShouldTerminate:, which
 * GTK's Quartz delegate does not forward to the app.quit action.
 * Replace it so Cmd-Q (and Apple-menu Quit) activates the quit
 * action, which saves settings and calls g_application_quit. */
static long
mednaffe_app_should_terminate (id delegate,
                               SEL _cmd,
                               id sender)
{
  (void) delegate;
  (void) _cmd;
  (void) sender;

  if (mednaffe_app_self != NULL)
    g_action_group_activate_action (G_ACTION_GROUP (mednaffe_app_self),
                                    "quit", NULL);

  /* NSTerminateLater: let the g_application_quit above shut the
   * application down itself. */
  return 2;
}

static void
mednaffe_app_install_terminate_delegate (void)
{
  static gboolean installed = FALSE;

  if (installed)
    return;
  installed = TRUE;

  id delegate = ((id (*)(id, SEL)) objc_msgSend) (NSApp,
                                                  sel_registerName ("delegate"));
  if (delegate == NULL)
    return;

  /* class_replaceMethod, not class_addMethod: GTK's Quartz delegate
   * already implements applicationShouldTerminate:. */
  class_replaceMethod (object_getClass (delegate),
                       sel_registerName ("applicationShouldTerminate:"),
                       (IMP) mednaffe_app_should_terminate, "l@:@");
}
#endif /* __APPLE__ */


MednaffeApp*
mednaffe_app_new (void)
{
  MednaffeApp * self = (MednaffeApp*) g_object_new (mednaffe_app_get_type(),
                                                    "application-id",
                                                    "com.github.AmatCoder.mednaffe",
                                                    "flags",
                                                    G_APPLICATION_FLAGS_NONE,
                                                    NULL);
  return self;
}



static void
mednaffe_app_main_window_destroyed (gpointer data,
                                    GObject* where_set)
{
  MednaffeApp* self = (MednaffeApp*) data;

  if (self->main_window == (MainWindow*) where_set)
    self->main_window = NULL;
}

static void
mednaffe_app_real_activate (GApplication* base)
{
  MednaffeApp* self = (MednaffeApp*) base;

#ifdef __APPLE__
  mednaffe_app_register_activation_observer ();
  mednaffe_app_install_reopen_delegate ();
  mednaffe_app_install_terminate_delegate ();
#endif

  /* On macOS closing the window hides it instead of destroying it,
   * so re-activation (Dock click, re-launch) must re-present the
   * existing window rather than create a duplicate. */
  if (self->main_window != NULL)
  {
    gtk_window_present ((GtkWindow*) self->main_window);
    return;
  }

  MainWindow* main_window = main_window_new ((GtkApplication*) base);
  self->main_window = main_window;
  g_object_weak_ref ((GObject*) main_window,
                     mednaffe_app_main_window_destroyed, self);
  main_window_start (main_window);
}


static void
mednaffe_app_init (MednaffeApp * self)
{
#ifdef __APPLE__
  mednaffe_app_self = self;
#endif
}


static void
mednaffe_app_class_init (MednaffeAppClass * klass)
{
  ((GApplicationClass *) klass)->activate = (void (*) (GApplication *)) mednaffe_app_real_activate;
}


int
main (int argc,
      char ** argv)
{
  MednaffeApp* mednaffe_app = mednaffe_app_new ();

  g_object_set_data_full ((GObject*) mednaffe_app, "name", g_strdup("Mednaffe"), g_free);
  g_object_set_data_full ((GObject*) mednaffe_app, "desc", g_strdup("A front-end (GUI) for mednafen emulator"), g_free);
  g_object_set_data_full ((GObject*) mednaffe_app, "copyright", g_strdup("Copyright © 2013-2024 AmatCoder"), g_free);
  g_object_set_data_full ((GObject*) mednaffe_app, "url", g_strdup("https://github.com/AmatCoder/mednaffe"), g_free);
  g_object_set_data_full ((GObject*) mednaffe_app, "version", g_strdup("0.9.3"), g_free);

  GList *icon_list = NULL;

  GdkPixbuf* icon = gdk_pixbuf_new_from_resource ("/com/github/mednaffe/mednaffe.png", NULL);
  icon_list = g_list_append (icon_list, icon);

  GdkPixbuf* icon16 = gdk_pixbuf_new_from_resource ("/com/github/mednaffe/mednaffe16.png", NULL);
  icon_list = g_list_append (icon_list, icon16);

  GdkPixbuf* icon32 = gdk_pixbuf_new_from_resource ("/com/github/mednaffe/mednaffe32.png", NULL);
  icon_list = g_list_append (icon_list, icon32);

  GdkPixbuf* icon48 = gdk_pixbuf_new_from_resource ("/com/github/mednaffe/mednaffe48.png", NULL);
  icon_list = g_list_append (icon_list, icon48);

  g_object_set_data ((GObject*) mednaffe_app, "icon_list", icon_list);



  gint result = g_application_run ((GApplication*) mednaffe_app, argc, argv);


  g_list_free_full (icon_list, (GDestroyNotify) g_object_unref);
  g_object_unref (mednaffe_app);

  return result;
}
