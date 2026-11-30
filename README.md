# Limeboy
Game Boy and Game Boy Advance emulator

The planning for this emulator was originally done in July and development began around 5 September. Within two weeks it has reached a stage where GB commercial games are now bootable. Game Boy Color mode is still missing. The source code is completely AI-free.

## Credits
The following resources were used in the making of this project:

### Gameboy core
* [Pan Docs](https://gbdev.io/pandocs/)
* [Gekkio's complete technical reference](https://gekkio.fi/files/gb-docs/gbctr.pdf)
* [The Cycle-Accurate Game Boy Docs](https://raw.githubusercontent.com/geaz/emu-gameboy/master/docs/The%20Cycle-Accurate%20Game%20Boy%20Docs.pdf)
* Blogs:
  * [Development of [q00.gb] - EmuDev.de](https://emudev.de/gameboy-emulator/overview/)
  * [Development of Goholint - Tigris.fr](https://blog.tigris.fr/2019/07/06/writing-an-emulator-its-all-about-the-journey/)
  * [Development of Coffee GB - Rekawek.eu](https://blog.rekawek.eu/2017/02/09/coffee-gb/)
  * [Gameboy - CodeSlinger.co.uk](http://www.codeslinger.co.uk/pages/projects/gameboy.html)
  <!-- * [Development of Play Kid - Toni Sagristà](https://tonisagrista.com/blog/2026/playkid/) -->
  * [An Introduction to Game Boy Emulation Using the Rust Programming Language](https://aquova.net/emudev/gb/index.html)
* [How Graphics worked on the Nintendo Game Boy | MVG](https://www.youtube.com/watch?v=zQE1K074v3s)

#### Sharp SM83
* [gbops](https://izik1.github.io/gbops/index.html)
* [gbz80(7) — Game Boy CPU instruction reference](https://rgbds.gbdev.io/docs/v1.0.1/gbz80.7)

### Gameboy Advance core
* [GBATEK (GBA only)](https://rust-console.github.io/gbatek-gbaonly)
* [gbadoc](http://gbadev.net/gbadoc/intro.html), partially sourced from [CowBite specs](https://web.archive.org/web/20120716150417/http://www.cs.rit.edu/~tjh8300/CowBite/CowBiteSpec.htm)
* [mGBA blog](https://mgba.io/tag/development/)
* [Tonc](https://coranac.com/tonc/text/toc.htm)
* [Copetti - Game Boy Advance Architecture](https://www.copetti.org/writings/consoles/game-boy-advance/)
* Blogs:
  * [Making a GBA emulator - Medium](https://medium.com/@julio.vidaurre/making-a-gba-emulator-fbf91b85979a)
  * [Hello, GBA! Journey of making an emulator — part 1](https://medium.com/@michelheily/hello-gba-journey-of-making-an-emulator-part-1-8793000e8606)
  * [Layle - GBA PPU](https://emudocs.layle.dev/GBA/PPU/)
  * [Layle - GBA Graphics](https://layle.me/posts/gba-graphics-1-tiles/)
* [How Graphics worked on the Nintendo Game Boy Advance | MVG](https://www.youtube.com/watch?v=mpNWEbZdXNw)

#### ARM7TDMI
* [ARM Architecture Reference Manual (July 1996)](https://archive.org/details/SCE-ARMref-Jul1996)
* [ARM7TDMI datasheet](https://www.dwedit.org/files/ARM7TDMI.pdf)
* [ARM Assembly Basics](https://azeria-labs.com/writing-arm-assembly-part-1/)
* [GB Enhanced+ source code](https://github.com/shonumi/gbe-plus) (licensed under GPL-2.0)
* [ygba source code](https://github.com/RidgeX/ygba) (licensed under BSD-3)

## To-Do:
* GB: Add FIFO emulation to PPU
* GB: Fix instruction timing and HALT bug
* GBA: Add Sound DMA and Game Pak DMA(?)