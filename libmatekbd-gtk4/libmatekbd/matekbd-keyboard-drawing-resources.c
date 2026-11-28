#include <gio/gio.h>

#if defined (__ELF__) && ( __GNUC__ > 2 || (__GNUC__ == 2 && __GNUC_MINOR__ >= 6))
# define SECTION __attribute__ ((section (".gresource.matekbd"), aligned (sizeof(void *) > 8 ? sizeof(void *) : 8)))
#else
# define SECTION
#endif

static const SECTION union { const guint8 data[1061]; const double alignment; void * const ptr;}  matekbd_resource_data = {
  "\107\126\141\162\151\141\156\164\000\000\000\000\000\000\000\000"
  "\030\000\000\000\310\000\000\000\000\000\000\050\006\000\000\000"
  "\000\000\000\000\000\000\000\000\002\000\000\000\003\000\000\000"
  "\005\000\000\000\005\000\000\000\057\077\346\220\005\000\000\000"
  "\310\000\000\000\014\000\114\000\324\000\000\000\330\000\000\000"
  "\113\120\220\013\002\000\000\000\330\000\000\000\004\000\114\000"
  "\334\000\000\000\340\000\000\000\324\265\002\000\377\377\377\377"
  "\340\000\000\000\001\000\114\000\344\000\000\000\350\000\000\000"
  "\317\003\072\200\000\000\000\000\350\000\000\000\011\000\114\000"
  "\364\000\000\000\370\000\000\000\247\117\336\033\003\000\000\000"
  "\370\000\000\000\016\000\166\000\010\001\000\000\031\004\000\000"
  "\201\321\040\031\001\000\000\000\031\004\000\000\005\000\114\000"
  "\040\004\000\000\044\004\000\000\160\145\162\151\160\150\145\162"
  "\141\154\163\057\003\000\000\000\157\162\147\057\005\000\000\000"
  "\057\000\000\000\001\000\000\000\153\145\171\142\157\141\162\144"
  "\057\000\000\000\004\000\000\000\163\150\157\167\055\154\141\171"
  "\157\165\164\056\165\151\000\000\032\017\000\000\001\000\000\000"
  "\170\332\345\127\115\163\332\060\020\275\347\127\250\072\266\143"
  "\014\244\235\144\072\306\231\174\220\064\223\317\011\344\354\221"
  "\355\005\124\024\311\225\004\011\235\376\370\112\066\041\020\004"
  "\216\235\036\062\323\243\127\373\126\273\117\373\344\125\160\360"
  "\364\300\320\024\244\242\202\167\160\253\321\304\010\170\042\122"
  "\312\207\035\174\337\077\365\366\361\101\270\023\174\362\074\164"
  "\006\034\044\321\220\242\107\252\107\150\310\110\012\150\267\321"
  "\156\066\232\310\363\012\247\317\036\172\020\051\174\107\066\254"
  "\371\262\146\312\065\310\001\111\040\334\101\050\220\360\153\102"
  "\045\050\304\150\334\301\103\075\376\202\137\366\337\155\264\276"
  "\142\077\367\023\361\117\110\064\112\030\121\252\203\317\364\370"
  "\204\022\046\206\030\321\324\300\224\111\041\031\121\035\061\062"
  "\023\023\035\115\051\074\142\213\063\310\114\212\014\244\236\041"
  "\116\036\240\203\023\302\243\201\110\046\012\207\247\204\051\010"
  "\374\147\007\267\177\054\144\012\062\172\244\251\036\341\360\133"
  "\231\273\246\232\001\106\132\022\256\030\321\044\146\306\070\003"
  "\263\333\005\314\142\101\144\212\056\363\034\313\002\031\116\350"
  "\157\013\177\143\236\051\050\055\305\054\262\207\021\145\104\002"
  "\327\070\354\313\111\051\120\317\062\210\106\324\272\247\071\247"
  "\153\000\303\054\113\121\176\156\234\060\057\377\354\340\151\054"
  "\236\346\034\273\316\347\310\254\346\207\123\004\365\254\173\153"
  "\341\277\236\306\224\052\232\127\353\312\271\316\101\272\060\102"
  "\122\303\013\321\246\273\160\150\332\114\323\204\260\267\000\125"
  "\106\022\243\001\034\266\235\336\156\206\110\142\067\212\314\131"
  "\220\245\302\235\144\115\264\026\374\065\145\113\370\326\112\200"
  "\032\354\325\145\320\205\233\213\114\351\231\335\021\170\272\021"
  "\230\023\261\152\333\134\176\121\173\254\371\255\314\273\361\025"
  "\314\225\107\014\014\207\346\322\360\062\013\331\224\106\155\302"
  "\112\110\253\012\225\220\000\235\202\212\122\030\220\011\323\325"
  "\043\300\324\264\257\331\371\354\344\042\272\275\071\277\356\167"
  "\357\242\253\233\376\371\315\165\164\165\330\273\100\177\220\143"
  "\345\207\371\132\136\076\272\357\367\215\371\366\256\333\353\071"
  "\354\167\335\313\356\141\257\233\257\124\311\155\242\300\264\204"
  "\110\306\145\145\005\176\321\000\153\166\243\261\261\021\331\033"
  "\150\170\312\010\117\253\323\067\240\214\125\107\145\102\321\342"
  "\306\150\156\053\312\231\175\340\073\044\120\123\026\307\114\050"
  "\250\046\213\304\102\076\272\054\054\264\266\042\326\065\265\365"
  "\052\373\117\033\267\375\057\032\327\125\276\273\364\115\145\127"
  "\372\313\024\065\127\202\330\144\042\073\317\154\377\053\125\325"
  "\267\203\242\065\172\326\065\275\145\044\312\044\330\011\065\132"
  "\031\241\076\300\217\275\144\326\175\367\124\265\165\262\152\355"
  "\127\034\043\062\146\036\021\043\301\114\312\176\375\133\267\122"
  "\224\367\113\240\312\061\226\253\176\163\053\267\352\266\362\152"
  "\211\053\213\101\061\220\172\246\077\206\240\325\002\261\142\106"
  "\346\341\222\011\256\114\066\155\034\076\117\163\201\277\342\124"
  "\012\365\366\162\354\161\361\377\162\140\137\031\347\311\004\371"
  "\114\272\210\236\113\157\116\315\342\215\350\025\343\253\227\277"
  "\021\375\347\150\013\340\113\375\201\277\364\124\375\013\206\147"
  "\201\074\000\050\165\165\141\171\051\155\141\164\145\057\000\000"
  "\000\000\000\000" };

static GStaticResource static_resource = { matekbd_resource_data.data, sizeof (matekbd_resource_data.data) - 1 /* nul terminator */, NULL, NULL, NULL };

G_MODULE_EXPORT
GResource *matekbd_get_resource (void);
GResource *matekbd_get_resource (void)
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
#pragma G_DEFINE_CONSTRUCTOR_PRAGMA_ARGS(matekbdresource_constructor)
#endif
G_DEFINE_CONSTRUCTOR(matekbdresource_constructor)
#ifdef G_DEFINE_DESTRUCTOR_NEEDS_PRAGMA
#pragma G_DEFINE_DESTRUCTOR_PRAGMA_ARGS(matekbdresource_destructor)
#endif
G_DEFINE_DESTRUCTOR(matekbdresource_destructor)

#else
#warning "Constructor not supported on this compiler, linking in resources will not work"
#endif

static void matekbdresource_constructor (void)
{
  g_static_resource_init (&static_resource);
}

static void matekbdresource_destructor (void)
{
  g_static_resource_fini (&static_resource);
}
