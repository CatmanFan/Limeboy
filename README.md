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
* CGB implementation:
   - [ ] APU: PCM_12 and PCM_34 registers for reading raw channel digital outputs.
   - [ ] MMU: KEY0 register for DMG compatability mode.
   - [X] MMU: KEY1 register for speed mode switching.
   - [ ] MMU: VDMA (GDMA and HDMA).
   - [ ] MMU: Other IO (infrared register, unknown registers).
   - [ ] MMU: Work RAM banks and corresponding register.
   - [ ] MMU: CGB bootrom implementation.
   - [ ] MMU: OAM DMA clocked twice as fast during double speed mode.
   - [ ] PPU: Extra VRAM bank and corresponding register.
   - [ ] PPU: Background palette RAM and object palette RAM.
   - [ ] PPU: Object priority mode with corresponding register, and CGB object priority.
   - [ ] PPU: No OAM bug and no STAT write bug.
   - [ ] PPU: BG/Win tile attributes with VRAM bank 1, x flip, y flip.
   - [ ] PPU: Fetch from either VRAM bank depending on tile attributes from background or objects.
   - [ ] PPU: Pixel shifter mixing logic for CGB mode.
   - [ ] Timer: Implement the extra system clock bit edge detection that can be used to clock the APU frame sequencer based on the CPU speed mode.
   - [X] Timer: Clocked twice as fast on double speed mode.
   - [X] CPU: Obligatory STOP instruction implementation alteast for CPU speed mode switching.
   - [X] CPU: Speed switching.
   - [X] CPU: Clocked twice as fast during double speed mode.