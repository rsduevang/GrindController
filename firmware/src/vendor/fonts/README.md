The BDF files are unmodified from
[u8g2 commit 761f68c](https://github.com/olikraus/u8g2/tree/761f68c0858aa370b4361d81ab8c4c452e76582e/tools/font/bdf).
`tools/build_fonts.py` creates the Latin-1 tables in `../font_data.h`; font
shapes, advance widths and offsets are retained. The renderer clips pixels to
the physical OLED and uses five rows with 12-pixel pitch.

- `6x10.bdf`: public-domain terminal font, as stated in its COPYRIGHT property.
- `helvR08.bdf`: Adobe/DEC permissive license and notices are retained in the
  source file, including permission to use, modify, distribute and sell.
- `profont11.bdf`: ProFont's MIT license is reproduced below, from the
  [upstream ProFont font documentation](https://github.com/olikraus/u8g2/wiki/fntgrpprofont).

ProFont — MIT License

Copyright (c) 2014 Carl Osterwald, Stephen C. Gilardi, Andrew Welch

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
