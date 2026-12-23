#include <gio/gio.h>

#if defined (__ELF__) && ( __GNUC__ > 2 || (__GNUC__ == 2 && __GNUC_MINOR__ >= 6))
# define SECTION __attribute__ ((section (".gresource.nexariskbd"), aligned (sizeof(void *) > 8 ? sizeof(void *) : 8)))
#else
# define SECTION
#endif

static const SECTION union { const guint8 data[893]; const double alignment; void * const ptr;}  nexariskbd_resource_data = {
  "\107\126\141\162\151\141\156\164\000\000\000\000\000\000\000\000"
  "\030\000\000\000\310\000\000\000\000\000\000\050\006\000\000\000"
  "\000\000\000\000\001\000\000\000\002\000\000\000\004\000\000\000"
  "\004\000\000\000\006\000\000\000\202\103\370\310\005\000\000\000"
  "\310\000\000\000\014\000\114\000\324\000\000\000\330\000\000\000"
  "\113\120\220\013\003\000\000\000\330\000\000\000\004\000\114\000"
  "\334\000\000\000\340\000\000\000\232\136\075\153\004\000\000\000"
  "\340\000\000\000\016\000\166\000\360\000\000\000\132\003\000\000"
  "\324\265\002\000\377\377\377\377\132\003\000\000\001\000\114\000"
  "\134\003\000\000\140\003\000\000\202\225\075\146\000\000\000\000"
  "\140\003\000\000\011\000\114\000\154\003\000\000\160\003\000\000"
  "\124\201\137\241\001\000\000\000\160\003\000\000\010\000\114\000"
  "\170\003\000\000\174\003\000\000\160\145\162\151\160\150\145\162"
  "\141\154\163\057\004\000\000\000\157\162\147\057\005\000\000\000"
  "\163\150\157\167\055\154\141\171\157\165\164\056\165\151\000\000"
  "\273\011\000\000\001\000\000\000\170\332\325\226\121\157\333\040"
  "\020\307\337\373\051\030\217\233\210\223\164\322\252\312\161\245"
  "\155\152\037\266\207\075\164\317\026\206\113\302\112\300\003\234"
  "\304\373\364\303\070\111\123\233\045\151\062\151\332\233\201\373"
  "\035\307\377\216\063\351\335\172\041\321\022\214\025\132\115\360"
  "\150\060\304\010\024\323\134\250\331\004\177\177\274\047\067\370"
  "\056\273\112\337\020\202\036\100\201\241\016\070\132\011\067\107"
  "\063\111\071\240\353\301\170\070\030\042\102\132\243\267\004\055"
  "\064\207\133\324\270\365\243\146\132\050\007\146\112\031\144\127"
  "\010\245\006\176\126\302\200\105\122\024\023\074\163\117\357\360"
  "\363\376\327\203\321\173\234\004\073\135\374\000\346\020\223\324"
  "\332\011\176\160\117\237\005\225\172\206\221\340\036\263\076\004"
  "\066\027\056\227\264\326\225\313\227\002\126\270\341\074\131\032"
  "\135\202\161\065\122\164\001\023\314\250\312\247\232\125\026\147"
  "\367\124\132\110\223\255\101\334\336\011\047\001\043\147\250\262"
  "\222\072\132\110\077\131\203\307\277\100\135\150\152\070\372\032"
  "\066\075\346\310\037\122\374\152\360\023\067\346\140\235\321\165"
  "\336\250\233\227\324\200\162\070\173\064\125\037\364\047\227\034"
  "\005\135\025\225\044\014\375\101\265\237\120\056\367\044\335\150"
  "\021\323\361\243\136\267\042\362\040\050\131\026\172\075\332\331"
  "\367\303\132\012\053\302\041\142\241\234\043\170\214\321\106\370"
  "\320\251\363\125\200\063\137\016\116\060\052\117\001\155\111\231"
  "\257\125\234\215\243\326\101\232\347\361\101\075\112\003\115\031"
  "\345\215\040\170\237\071\103\223\163\165\271\110\233\203\372\214"
  "\156\376\210\364\104\152\035\111\177\145\347\132\162\060\111\007"
  "\110\042\304\337\360\222\046\155\166\174\323\350\056\276\052\223"
  "\233\312\246\254\321\054\334\207\321\077\115\150\134\232\176\374"
  "\225\163\076\307\341\010\205\123\337\214\150\072\100\007\353\207"
  "\041\151\001\062\332\260\202\207\375\250\272\250\360\075\203\064"
  "\237\070\343\376\040\013\137\147\244\354\102\307\366\077\111\273"
  "\043\372\275\026\065\300\100\054\301\346\034\246\264\222\221\106"
  "\171\240\226\056\310\311\047\251\055\134\224\223\340\341\304\234"
  "\254\204\342\172\105\130\027\371\077\062\322\273\023\007\123\022"
  "\131\274\352\256\364\332\106\332\136\161\262\022\174\006\316\356"
  "\176\172\057\246\221\377\021\227\132\131\037\344\030\147\333\213"
  "\225\046\057\214\216\242\344\103\140\067\351\213\260\235\311\115"
  "\060\251\165\265\204\235\367\120\130\033\305\166\217\030\322\076"
  "\142\110\170\304\044\133\157\073\160\137\231\275\267\324\157\141"
  "\143\375\350\000\050\165\165\141\171\051\057\000\001\000\000\000"
  "\153\145\171\142\157\141\162\144\057\000\000\000\002\000\000\000"
  "\156\145\170\141\162\151\163\057\000\000\000\000" };

static GStaticResource static_resource = { nexariskbd_resource_data.data, sizeof (nexariskbd_resource_data.data) - 1 /* nul terminator */, NULL, NULL, NULL };

G_MODULE_EXPORT
GResource *nexariskbd_get_resource (void);
GResource *nexariskbd_get_resource (void)
{
  return g_static_resource_get_resource (&static_resource);
}
/* GLIB - Library of useful routines for C programming
 * Copyright (C) 1995-1997  Peter Mattis, Spencer Kimball and Josh MacDonald
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.	 See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see <http://www.gnu.org/licenses/>.
 */

/*
 * Modified by the GLib Team and others 1997-2000.  See the AUTHORS
 * file for a list of people on the GLib Team.  See the ChangeLog
 * files for a list of changes.  These files are distributed with
 * GLib at ftp://ftp.gtk.org/pub/gtk/.
 */

#ifndef __G_CONSTRUCTOR_H__
#define __G_CONSTRUCTOR_H__

/*
  If G_HAS_CONSTRUCTORS is true then the compiler support *both* constructors and
  destructors, in a usable way, including e.g. on library unload. If not you're on
  your own.

  Some compilers need #pragma to handle this, which does not work with macros,
  so the way you need to use this is (for constructors):

  #ifdef G_DEFINE_CONSTRUCTOR_NEEDS_PRAGMA
  #pragma G_DEFINE_CONSTRUCTOR_PRAGMA_ARGS(my_constructor)
  #endif
  G_DEFINE_CONSTRUCTOR(my_constructor)
  static void my_constructor(void) {
   ...
  }

*/

#ifndef __GTK_DOC_IGNORE__

#if  __GNUC__ > 2 || (__GNUC__ == 2 && __GNUC_MINOR__ >= 7)

#define G_HAS_CONSTRUCTORS 1

#define G_DEFINE_CONSTRUCTOR(_func) static void __attribute__((constructor)) _func (void);
#define G_DEFINE_DESTRUCTOR(_func) static void __attribute__((destructor)) _func (void);

#elif defined (_MSC_VER)

/*
 * Only try to include gslist.h if not already included via glib.h,
 * so that items using gconstructor.h outside of GLib (such as
 * GResources) continue to build properly.
 */
#ifndef __G_LIB_H__
#include "gslist.h"
#endif

#include <stdlib.h>

#define G_HAS_CONSTRUCTORS 1

/* We do some weird things to avoid the constructors being optimized
 * away on VS2015 if WholeProgramOptimization is enabled. First we
 * make a reference to the array from the wrapper to make sure its
 * references. Then we use a pragma to make sure the wrapper function
 * symbol is always included at the link stage. Also, the symbols
 * need to be extern (but not dllexport), even though they are not
 * really used from another object file.
 */

/* We need to account for differences between the mangling of symbols
 * for x86 and x64/ARM/ARM64 programs, as symbols on x86 are prefixed
 * with an underscore but symbols on x64/ARM/ARM64 are not.
 */
#ifdef _M_IX86
#define G_MSVC_SYMBOL_PREFIX "_"
#else
#define G_MSVC_SYMBOL_PREFIX ""
#endif

#define G_DEFINE_CONSTRUCTOR(_func) G_MSVC_CTOR (_func, G_MSVC_SYMBOL_PREFIX)
#define G_DEFINE_DESTRUCTOR(_func) G_MSVC_DTOR (_func, G_MSVC_SYMBOL_PREFIX)

#define G_MSVC_CTOR(_func,_sym_prefix) \
  static void _func(void); \
  extern int (* _array ## _func)(void);              \
  int _func ## _wrapper(void);              \
  int _func ## _wrapper(void) { _func(); g_slist_find (NULL,  _array ## _func); return 0; } \
  __pragma(comment(linker,"/include:" _sym_prefix # _func "_wrapper")) \
  __pragma(section(".CRT$XCU",read)) \
  __declspec(allocate(".CRT$XCU")) int (* _array ## _func)(void) = _func ## _wrapper;

#define G_MSVC_DTOR(_func,_sym_prefix) \
  static void _func(void); \
  extern int (* _array ## _func)(void);              \
  int _func ## _constructor(void);              \
  int _func ## _constructor(void) { atexit (_func); g_slist_find (NULL,  _array ## _func); return 0; } \
   __pragma(comment(linker,"/include:" _sym_prefix # _func "_constructor")) \
  __pragma(section(".CRT$XCU",read)) \
  __declspec(allocate(".CRT$XCU")) int (* _array ## _func)(void) = _func ## _constructor;

#elif defined(__SUNPRO_C)

/* This is not tested, but i believe it should work, based on:
 * http://opensource.apple.com/source/OpenSSL098/OpenSSL098-35/src/fips/fips_premain.c
 */

#define G_HAS_CONSTRUCTORS 1

#define G_DEFINE_CONSTRUCTOR_NEEDS_PRAGMA 1
#define G_DEFINE_DESTRUCTOR_NEEDS_PRAGMA 1

#define G_DEFINE_CONSTRUCTOR_PRAGMA_ARGS(_func) \
  init(_func)
#define G_DEFINE_CONSTRUCTOR(_func) \
  static void _func(void);

#define G_DEFINE_DESTRUCTOR_PRAGMA_ARGS(_func) \
  fini(_func)
#define G_DEFINE_DESTRUCTOR(_func) \
  static void _func(void);

#else

/* constructors not supported for this compiler */

#endif

#endif /* __GTK_DOC_IGNORE__ */
#endif /* __G_CONSTRUCTOR_H__ */

#ifdef G_HAS_CONSTRUCTORS

#ifdef G_DEFINE_CONSTRUCTOR_NEEDS_PRAGMA
#pragma G_DEFINE_CONSTRUCTOR_PRAGMA_ARGS(nexariskbdresource_constructor)
#endif
G_DEFINE_CONSTRUCTOR(nexariskbdresource_constructor)
#ifdef G_DEFINE_DESTRUCTOR_NEEDS_PRAGMA
#pragma G_DEFINE_DESTRUCTOR_PRAGMA_ARGS(nexariskbdresource_destructor)
#endif
G_DEFINE_DESTRUCTOR(nexariskbdresource_destructor)

#else
#warning "Constructor not supported on this compiler, linking in resources will not work"
#endif

static void nexariskbdresource_constructor (void)
{
  g_static_resource_init (&static_resource);
}

static void nexariskbdresource_destructor (void)
{
  g_static_resource_fini (&static_resource);
}
