/*
 * Copyright 1999 SuSE, Inc.
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation, and that the name of SuSE not be used in advertising or
 * publicity pertaining to distribution of the software without specific,
 * written prior permission.  SuSE makes no representations about the
 * suitability of this software for any purpose.  It is provided "as is"
 * without express or implied warranty.
 *
 * SuSE DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING ALL
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL SuSE
 * BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION
 * OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
 * CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 *
 * Author:  Keith Packard, SuSE, Inc.
 */

/* Raster derived from the bundled X11 misc-fixed 6x13 font. */
static const unsigned char apps_font[95][8] = {
    {0, 0, 0, 0, 0, 0, 0, 0},
    {4, 4, 4, 4, 4, 0, 4, 0},
    {10, 10, 0, 0, 0, 0, 0, 0},
    {0, 10, 31, 10, 10, 10, 0, 0},
    {4, 30, 5, 14, 20, 15, 4, 0},
    {18, 21, 8, 4, 10, 21, 9, 0},
    {0, 2, 5, 2, 25, 9, 22, 0},
    {4, 4, 0, 0, 0, 0, 0, 0},
    {4, 4, 2, 2, 2, 4, 4, 0},
    {4, 4, 8, 8, 8, 4, 4, 0},
    {4, 21, 21, 4, 0, 0, 0, 0},
    {0, 0, 4, 31, 4, 0, 0, 0},
    {0, 0, 0, 0, 0, 12, 4, 0},
    {0, 0, 0, 31, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 4, 14, 0},
    {16, 16, 8, 4, 2, 1, 1, 0},
    {4, 10, 17, 17, 17, 10, 4, 0},
    {4, 6, 4, 4, 4, 4, 31, 0},
    {14, 17, 16, 8, 2, 1, 31, 0},
    {31, 16, 4, 14, 16, 17, 14, 0},
    {8, 8, 10, 10, 31, 8, 8, 0},
    {31, 1, 13, 19, 16, 17, 14, 0},
    {14, 17, 1, 15, 17, 17, 14, 0},
    {31, 16, 8, 4, 2, 2, 2, 0},
    {14, 17, 17, 14, 17, 17, 14, 0},
    {14, 17, 17, 30, 16, 17, 14, 0},
    {0, 0, 14, 4, 0, 4, 14, 0},
    {0, 0, 14, 4, 0, 12, 4, 0},
    {16, 8, 2, 1, 4, 8, 16, 0},
    {0, 0, 31, 0, 31, 0, 0, 0},
    {1, 2, 8, 16, 4, 2, 1, 0},
    {14, 17, 16, 8, 4, 0, 4, 0},
    {14, 17, 25, 21, 13, 1, 30, 0},
    {4, 10, 17, 17, 17, 17, 17, 0},
    {15, 18, 18, 14, 18, 18, 15, 0},
    {14, 17, 1, 1, 1, 17, 14, 0},
    {15, 18, 18, 18, 18, 18, 15, 0},
    {31, 1, 1, 15, 1, 1, 31, 0},
    {31, 1, 1, 15, 1, 1, 1, 0},
    {14, 17, 1, 1, 17, 17, 14, 0},
    {17, 17, 17, 31, 17, 17, 17, 0},
    {14, 4, 4, 4, 4, 4, 14, 0},
    {28, 8, 8, 8, 8, 9, 6, 0},
    {17, 17, 5, 3, 9, 17, 17, 0},
    {1, 1, 1, 1, 1, 1, 31, 0},
    {17, 17, 21, 21, 17, 17, 17, 0},
    {17, 19, 21, 21, 25, 17, 17, 0},
    {14, 17, 17, 17, 17, 17, 14, 0},
    {15, 17, 17, 15, 1, 1, 1, 0},
    {14, 17, 17, 17, 17, 21, 14, 0},
    {15, 17, 17, 15, 9, 17, 17, 0},
    {14, 17, 1, 14, 16, 17, 14, 0},
    {31, 4, 4, 4, 4, 4, 4, 0},
    {17, 17, 17, 17, 17, 17, 14, 0},
    {17, 17, 17, 10, 10, 4, 4, 0},
    {17, 17, 17, 21, 21, 21, 10, 0},
    {17, 17, 10, 4, 10, 17, 17, 0},
    {17, 17, 10, 4, 4, 4, 4, 0},
    {31, 16, 8, 4, 2, 1, 31, 0},
    {2, 2, 2, 2, 2, 2, 2, 0},
    {1, 1, 2, 4, 8, 16, 16, 0},
    {8, 8, 8, 8, 8, 8, 8, 0},
    {4, 10, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {8, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 14, 16, 17, 25, 22, 0},
    {1, 1, 15, 17, 17, 17, 15, 0},
    {0, 0, 14, 17, 1, 17, 14, 0},
    {16, 16, 30, 17, 17, 17, 30, 0},
    {0, 0, 14, 17, 1, 17, 14, 0},
    {12, 18, 2, 15, 2, 2, 2, 0},
    {0, 0, 14, 17, 17, 30, 16, 14},
    {1, 1, 13, 19, 17, 17, 17, 0},
    {0, 4, 6, 4, 4, 4, 14, 0},
    {0, 8, 12, 8, 8, 8, 9, 6},
    {1, 1, 9, 5, 5, 9, 17, 0},
    {6, 4, 4, 4, 4, 4, 14, 0},
    {0, 0, 11, 21, 21, 21, 17, 0},
    {0, 0, 13, 19, 17, 17, 17, 0},
    {0, 0, 14, 17, 17, 17, 14, 0},
    {0, 0, 15, 17, 17, 15, 1, 1},
    {0, 0, 30, 17, 17, 30, 16, 16},
    {0, 0, 13, 19, 1, 1, 1, 0},
    {0, 0, 14, 17, 8, 17, 14, 0},
    {0, 2, 15, 2, 2, 18, 12, 0},
    {0, 0, 17, 17, 17, 25, 22, 0},
    {0, 0, 17, 17, 10, 10, 4, 0},
    {0, 0, 17, 17, 21, 21, 10, 0},
    {0, 0, 17, 10, 4, 10, 17, 0},
    {0, 0, 17, 17, 25, 22, 16, 14},
    {0, 0, 31, 8, 2, 1, 31, 0},
    {4, 4, 4, 3, 4, 4, 4, 0},
    {4, 4, 4, 4, 4, 4, 4, 0},
    {4, 4, 4, 24, 4, 4, 4, 0},
    {18, 21, 0, 0, 0, 0, 0, 0},
};
