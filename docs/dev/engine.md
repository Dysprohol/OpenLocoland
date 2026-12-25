# The engine: rendering, scripts, pictures, trains, player

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## Rendering

The renderer is one object, `g_graphics` (struct `Graphics` in `re/types.txt`, created by
`World_Construct`, set up by `Graphics_Init`): DirectDraw 7 surfaces (front buffer, back
buffer, a hardware z-buffer and a system-memory 16-bit depth buffer) and a Direct3D 7 HAL
device. Each frame `GameWorld_Run` calls `Graphics_BeginScene` (restores lost surfaces),
`Graphics_DrawScene` and `Graphics_EndScene`.

`Graphics_DrawScene` draws the world layers 0-10 (`World_DrawLayer`, `Vid.layer`):
- layers 0-1 (map ground, texture tiles of `GroundVid`) as Direct3D textured quads; tiles
  with height data are also blitted into the depth buffer;
- layers 2-4 (RLE sprites, `SpriteVid`) in software, straight into the locked back buffer,
  pixel by pixel against the depth buffer and `g_drawDepth`, clipped to `g_drawClip*`;
- then the scene is closed, the depth buffer is copied into the hardware z-buffer
  (`Graphics_CopyDepthToZBuffer`) and a second scene draws layers 5-10 with Direct3D (alpha
  blending, z test), the shadows, the weather (rain, snow, snow on the ground, fog of
  regions, squall, earthquake - `ENV_` bits from `SetEnvironment` and the map's `GRPH`);
- finally the timed screen effects of script `Effect` (`Graphics_DrawEffects`: `EFF_NUKE`
  flash, `SCROLL`, `FADE`/`FADE_IN`/`FADE_OUT` as blended full-screen quads, `ALPHAAPPEAR`
  fading out a snapshot of the previous screen). `EFF_NUKE` is every flash of the screen there is: the storm's
  lightning (`daynight.lgc`, only in a clear sky or while rain of type 0 falls, timed by the script's `Random`),
  the nuclear blast (VID 345's event `F345_15`), the volcano (VID 290), the captures, the win and the outro's
  salute - three quads of `Graphics_BrightenRect` (0x40fe21/3b/55), the screen times (1 + colour)^3 at k's peak,
  k up in a ninth of the 2304 ms and down over the rest. The player's FLASHES row (517, `side_flash.cpp`) draws
  them as they are, as one slow glow a third as bright (SOFT: +0.14 where FULL is +0.45), or not at all; measured on mission 15 at 1024x768 (FULL) the
  picture's mean relative luminance goes up by 0.45 in 0.55 s at each strike (`LOCOFIX_TEST_LUMA`,
  `tools/flash_luma.py`).

`Graphics_EndScene` presents: `Flip` in full screen, `Blt` of the view rectangle to the
window otherwise. Colours of VID images pass through `Gamma` (multiply + add per channel):
the map gamma (`SetGamma`, `GRPH`) is applied to every VID's palette when it changes, not
per frame. Movies (`PlayMovie`) play through DirectShow in a 640x480 child window over the
game; while one plays the frame is not presented. Debug overlays use `Graphics_DrawLine` /
`Graphics_DrawRect` (2x2 points in the back buffer) and `Graphics_Printf` (GDI text).

The objects drawn are the world's 16 layer lists (`World.layers`, `ObjectList`): `ObjectList_Add` appends, an
object leaving the world leaves a null slot (`World_RemoveObject`), and `Game_Step` closes the gaps, the objects in
their order, on a step whose game time is a multiple of 4 ms. `Graphics_DrawVid` draws a picture through an object
of its own made on its stack, which adds itself to a layer list and leaves its slot empty again - each health bar,
each character of the editor's texts. A paused game's clock stands still, so LocoFix compacts the lists itself
after a frame whose clock did not move (`layer_lists.cpp`, fix 103, `BUGS.md` F39).

**Locks under dgVoodoo.** The engine draws in 16-bit colour, but dgVoodoo draws the back buffer in 32-bit
colour. A lock of the back buffer waits for the GPU to finish what was drawn and gives the CPU a 16-bit copy (each
channel cut to its top 5 or 6 bits); at the unlock dgVoodoo puts back from that copy only around what the CPU
changed: for every pixel whose value changed, the 2 x 2 block with that pixel at its bottom right - the pixel and
its left, upper and upper-left neighbours - gets the copy's 16-bit colour (widened again by repeating the top
bits); every other pixel keeps its finer colour, and a pixel written with the value it had changes nothing (found
in held frames of mission 13 with test pixels written into the minimap's lock: single pixels, runs, a column, the
same value written back). So what Direct3D drew after a frame's last lock is shown with finer colours than the
16-bit picture, and the picture depends on where the locks are: a lock that is moved or left out changes the colour
of a few pixels - those next to software-drawn pixels on a part Direct3D blended after the lock before. A lock in
which nothing changes leaves the picture as it was. A Blt of the back buffer into a 16-bit surface (a texture or an
off-screen surface in video memory) cuts the colour exactly as a lock's copy does, and a Blt back widens it as the
unlock does, without waiting for the GPU (LocoFix fix 58 does the minimap's locks that way). Each lock after Direct3D
drawing costs a wait for the GPU whatever its rectangle (the minimap's 400 x 300 lock as much as the whole
buffer); a lock with no Direct3D drawing since the last unlock costs almost nothing. The depth buffer is a
system-memory surface, but after a Blt into it (the ground's heights, `Graphics_Clear`'s depth fill) its next lock
waits as well (LocoFix fix 56). A Blt from a system-memory surface has dgVoodoo upload the whole surface, whatever
rectangle is copied: a 1920 x 1080 one 1.2 ms a Blt in the test rig, one of a text's size 0.02 ms (LocoFix fix 60).

**Lost surfaces** (`src/LocoFix/lost_surfaces.cpp`, `BUGS.md` F22). DirectDraw takes the surfaces
away whenever a full-screen game is not the window in front - Alt+Tab, a window or a notification
over it, the lock screen; in a window a display mode change does it - and dgVoodoo reports it as
the real DirectDraw does: `IsLost`, `Lock`, `Flip`, `Blt` and the Direct3D calls return
`DDERR_SURFACELOST` (0x887601C2), and `RestoreAllSurfaces` fails with `DDERR_NOEXCLUSIVEMODE`
(0x887600E1) until the game is in front again. The engine's only answer is in
`Graphics_BeginScene`: front or back buffer lost -> "Restore surface", `RestoreAllSurfaces`,
`Graphics_ReloadPalettes`, and the frame goes on whatever the result. On surfaces it could not
restore, the Direct3D calls fail ("3dBeginScene for PreTact", a "DrawPrimitive" error per call) and
the lazy software locks (`Graphics_LockBackBuffer`, `Graphics_LockDepthBuffer` and the copies of
them inlined in `SpriteVid_Draw` and the other software drawing: lock when `backBufferBits` /
`depthBits` is 0) log "Couldn't lock", leave the pointer 0 and draw through it: an access violation
in `SpriteVid_Draw` (0x4516B9, 0x451D74), "EXCEPTION!" in `error.log`, and the engine's exception
filter (0x419820) faults on top of it. LocoFix now:
- checks the front, back and depth buffer before every frame (its own call of `Graphics_BeginScene`
  in `GameWorld_Run`, 0x4236b8): when one is lost it calls `RestoreAllSurfaces` and
  `Graphics_ReloadPalettes` itself, and while that fails it returns 1, which `GameWorld_Run`
  already takes as "no frame" (the original never returned it): nothing is drawn or updated, the
  game time is held as the engine holds it for an inactive game (`g_gameTime = g_prevGameTime`) and
  the loop sleeps 10 ms. The frame after a successful restore draws the whole picture again (the
  textures keep their pictures under dgVoodoo; nothing reloads them);
- guards `Lock` and `Unlock` of the surfaces' `IDirectDrawSurface7` vtable (dgVoodoo's, found from
  `g_graphics`' surfaces at the first loading frame): a lock from the game's code or LocoFix's that
  fails - a surface lost in the middle of a frame - gets a stand-in buffer of the surface's size and
  `DD_OK`, so that frame's software drawing goes into it, and its `Unlock` ends the stand-in; the next
  frame restores the surfaces. Any other caller gets the real result.
`LocoFix.log` has one line when the surfaces are lost and one when they are back ("restored (N frames
skipped, ms, locks given a stand-in)"); `error.log` gets none of the failed frames' errors.
Test mode (`LOCOFIX_TEST`) keeps the game active behind other windows, so a full-screen test game
that is not in front skips its frames until it is.

**The fog buffer** (`src/LocoFix/fog_buffer.cpp`, `BUGS.md` F23). `Graphics_Init` makes three
256x256 scratch textures: the grey one (+0xbd4, P8 with a grey palette, R5G6B5 without P8), the rgb
one (+0xbd8) and the alpha one (+0xbdc). `Graphics_DrawFog` (a region's fog) and
`Graphics_DrawGroundSnow` (`ENV_GROUND_SNOW`) build a mask from the depth buffer at a quarter of
the screen's resolution in the grey texture - the fog the visible part of its region, the snow the
whole screen - and draw it over the screen; both step through it with the pitch its lock returns,
and `Texture_Draw` / `Texture_DrawZ` divide the texels by the texture's own width and height, so
only the texture's size ties them to 1024x1024 pixels. `Graphics_DrawLight` takes the grey and the
rgb texture in turn for a light of at most 0x200 to each side, `EFF_ALPHAAPPEAR` draws its snapshot
in 256x256 pieces through the rgb texture and `GroundVid2_Draw` puts one sprite through the alpha
texture: none of them depends on the screen. LocoFix gives fog and ground snow a texture of their
own, put at +0xbd4 for the length of those two calls: the smallest power of two holding a quarter of
the chosen resolution on each side (512x512 at 1920x1080, 1024x512 at 2560x1440, 1024x1024 at
3840x2160; a logical screen is never bigger), made like the grey one (P8 with its palette, or what
`Texture_Construct` falls back to) at the first `Graphics_ReloadPalettes` (the end of
`Graphics_Init`) and again at the later ones (after a surface restore), as the engine remakes the
grey one. Up to 1024x1024 pixels none is made. The grey texture stays 256x256 for the lights, so
their cost stays as it was (a light locks and fills it, or the rgb texture, every time; a first
version that made the grey texture itself bigger measured slower in mission 14 at 2560x1440, though
within the spread of runs on a busy machine). If the texture cannot be made, fog and ground snow
are left out on a screen the grey texture does not cover (logged once) instead of writing past it.
`LocoFix.log` says "fog buffer: 512x512 (P8) for the 1920x1080 screen". No shipped mission turns
ground snow on (no map's `GRPH` has 0x40 and no script sets it).

**The rain** (`src/LocoFix/rain.cpp`, `BUGS.md` F27). `Graphics_DrawRain` draws `ENV_RAIN` (the
missions' `StartRain` of `daynight.lgc`: missions 3 and 6 now and then, 15 by its script) as drops
of two vertices each (a line list, source-alpha blended, z-tested against the ground): a drop of
length 15-65 starts at a depth that it loses as it falls, so it lives for 250-750 px of fall, slanted
by the wind (`g_sinTable[windDirection] * wind`). The engine keeps 250, and a drop made again
starts in the top 40 px - only the 50th and later of one frame anywhere down the view, which steady
rain (about 7 a frame) never reaches. So the rain was made for 768 px: there it thins toward the
bottom (by rows of 64 px from about 0.57 drops near the top to 0.02 at the bottom, simulated), on a
higher view the rest stays dry. LocoFix has the function in C++ with the same steps and the same
calls of `rand()`, and from a view bigger than 1024x768 on gives it as many drops as the original
has per 1024 x 768 px (and the "50" with them), and on a view higher than 768 px a drop made again
starts in the top band only with the chance (768 / height)², else anywhere in the view - so the rain
reaches the bottom (simulated at 1080 px: from 0.49 at the top to 0.17 at the bottom, at 1440 px
from 0.42 to 0.26). Up to 1024x768 it is the original. Falling snow (`Graphics_DrawSnow`, 1000
flakes) wraps round the view and covers it whole; its flakes are not more on a bigger view, so the
snow is thinner there (4.7 times at 2560x1440).

**Random numbers** (`src/LocoFix/draw_random.cpp`, fix 196 in `changes.md`). The exe has one generator, the C
runtime's `rand()` (`crt_rand` 0x456efc: `holdrand = holdrand * 214013 + 2531011`, bits 16-30 returned; the state
`holdrand` 0x47fa6c), seeded by `Level_Load` with `timeGetTime` (`crt_srand` 0x456ef2; the recorder's `-Seed` pins it).
The exe calls it from 84 places, and the census of `recorder.cpp` (test mode, `working.md` "A record of a level's
units") names every call by its call site:
- *the simulation*: the objects' updates and actions (`Object_Update`, `Object_Action`, `Object_FindTarget`,
  `Object_SpawnChildren`, `Unit_Action`, `Unit_Move`, `Creature_*`, `CivRobot_*`, `Avia_*`, `Engine_UpdateAttack`,
  `Train_Update`), `Cannon_Construct`, `Object_Construct` of an object the game makes (up to 4: an offset of +-8 px when
  its VID has flag 0x100, the start frame of its animation unless it has 0x1000000, its first `updateTime`) and the
  scripts' `Random` (`Script_CallExtern`, through `script_random.cpp`'s trampoline);
- *the drawing*: the earthquake's shake in `Graphics_DrawScene` (2 a frame while `ENV_EARTHQUAKE` is on), the snow
  (`Graphics_DrawSnow`, 6 sites: about 1700 a frame on mission 16), the rain (`Graphics_DrawRain`, 3 a drop made
  again; `rain.cpp` makes more drops on a bigger view) and `Graphics_DrawVid` (0x411a00), whose stand-in object goes
  through `Object_Construct`: the loading frame while a level loads (VID 0), the health and ammo bars and the unit's
  number over every unit `World_ShowsUnitInfo` lets through (all of them with World flag 0x400, the key i; else the one
  under the cursor - VIDs 459, 461, 462 and 8: flags 0x2800, so a start frame by `rand()`, about 2 a bar) and LocoFix's
  editor pictures;
- *the sound*: `SoundChannel_PickRandom` (one a sound started; `PlaySFX` starts a sound only when it is loud enough
  after its distance from the camera's middle, `Object_PlaySfx`, so it depends on the camera, the window and the sound
  volume) and `SoundBuffer_Process` (one a frame while music plays, so on the music volume; the test rig's quiet runs
  have neither).

So what was drawn and heard changed the simulation (measured with a fixed seed and a fixed 16 ms step, LocoFix.log and
records): two runs of one build with the same seed parted at the first frame already - the loading frame, drawn as
often as the load takes, took 20-40 numbers by run; the rain took 750 in its first frame and 22-25 a frame after (more
on a smaller view: the drops leave it sooner), the snow about 1600 a frame, the earthquake 2, the bars of 11 units 22,
the sound about one; LocoFix's state bar took one a side tile it makes (6 at 1600x900), and every picture of
`Graphics_DrawVid` left an empty slot at the end of its layer list (`Object_AddToWorld`; `Game_Step` compacts the lists
only on a step whose game time is a multiple of 4 ms) - with all bars shown, a run at 1280x1024 parted from one at
800x600 at frame 5 for that alone. Since fix 196 the drawing and the sound have a generator of their own
- the same arithmetic, its own state, seeded at each level load from the simulation's state after the load (read, not
taken) -: the 13 call sites of those functions call `draw_rand()`, `rain.cpp` too, and `Graphics_DrawVid` runs with the
drawing's state in `holdrand` (the simulation's put aside and back) and gives back the empty slots its stand-in left at
a list's end. The interface's objects made through the engine take the drawing's numbers too (`draw_random.h`
`DrawRandomScope`): the state bar and its side tiles, the panels, the message lines, the mouse tip, the route markers of
the player's train. Since then a seeded run with a fixed step gives the same world - game time, random state, every
object but the interface's - frame for frame at 640x480, 800x600 and 1280x1024 (LocoFixDraw also 1600x900), with rain,
snow, an earthquake, every unit's bar, the sound on, and a zoom in the middle of the run. The scripts' value stack is
not the same between window sizes: from about 15 s into mission 1 a script keeps screen positions of the interface in
two of its locals, and with the music on a file handle's number differs.

**What the game's logic may touch** (`src/LocoFix/logic_side.cpp`, `draw_random.cpp`, `fpu_word.cpp`; changes.md 196,
202-206). The logic - `Game_Step`, the scripts, the control input, the objects' updates, the sound's queue - may read
the world (the objects, `g_gameTime`, the rail network, the map), its own random state, the wind, the scripts'
variables and the players' input (mouse and keys, which in lockstep become orders), with the x87 control word 0x007f.
It must not read or be written by what is drawn or heard, and it is not any more:
- random numbers: the drawing, the sound and the interface take their own (above, fix 196);
- the layer lists: `Graphics_DrawVid`'s stand-ins give back the slots they add (fix 196);
- the wind: `Graphics_UpdateSquall` (0x4102d0, `ENV_SQUALL`: the wind raised for 2 s of game time and lowered for
  2 s; a random squall in 15 of the 20 missions, `SQUALL` of their scripts and `environmenttact.lgc`) wrote
  `Graphics.wind` from inside `Graphics_DrawScene` (0x40f6a7), and `Object_ComputeMove` drifts the objects of VID flag
  0x1000 by it; it is called right after the scene now, from the scene's call in `GameWorld_Run` (0x423a0f) - the same
  point of the step for every reader (fix 203);
- the picture: `Class7_Action` (0x418b90, act 0x25 `ACT_COOR_ATTACK`) aimed a shot at a point on the screen at the
  height read from the depth buffer under it (off the screen at the ground's). No VID of the game is of class 7, so no
  mission reached it; it takes the ground's height always now (fix 204, `BUGS.md` F47);
- the heap: bits 16-31 of an object's flags were left by `Object_Construct` from the memory it was made in; nothing
  read them, they start from 0 now (fix 205, `BUGS.md` F48). And a field a constructor leaves unset held what an earlier
  object left in that memory (the C runtime's small-block heap reuses blocks as they are): `CivRobot_Construct`
  (0x437180) never sets +0xb4, the flag that makes `CivRobot_Action` (0x437860) look for the nearest object at once, so a
  civil robot of mission 4 made its first choice now or at the next 2048 ms by chance, and two runs of one seed parted
  at frame 5; the engine's `operator new` (`crt_new` 0x456b11) clears every block now (fix 206, `BUGS.md` F49), as
  fresh pages are;
- the FPU: see the next paragraph (fix 202).
What the logic still reads that is a player's own, each checked: the camera and the screen through the scripts'
`ScreenX` / `ScreenY` (119, 120), `ToScreenX` / `ToScreenY` (125, 126), `GetInputX` / `GetInputY` (109, 110: the
mouse's map point), `GetScreenInputX` / `GetScreenInputY` (244, 245) and `PlaySFXFromCoor` (135) - used by the menus
(`menu.lgc`, `logo.lgc`, `menutact.lgc`, `menuend.lgc`), the keys (`dokeys.lgc`: input), the cheat `explode.lgc`
(input), `SetPositionCenter` of `ai_functions.lgc` (camera only, no caller) and mission 1's tutorial texts
(`l01.lgc` `PrintTextAtCenterAndBottomFromFile`: the text's object placed at `ScreenX() / 2`, `ScreenY() - 70`, the
interface); nothing of these makes a decision of the game. Those values stay in the parameters and the variables
declared inside the script's functions, which are slots of the value stack too: a function runs to its end inside a
frame, so between frames these hold what the last call left (the test record keeps them apart from the script's
variables). With the music on, a file handle `FOpen` gives that function (an address in the C runtime's table of open
files, the music holding one more) is such a value too. The camera moved by the earthquake and by `EFF_SCROLL` while
drawing is put back after the scene. The real clock: `Game_Step`'s step (the real time since the last frame) and
`GetEffectState` (148, the missions' intros end when the fade is half way, `g_realTime`) - a fixed step would take
them over. The test record (`working.md` "A record of a level's units") has all of the logic's part in one line a
frame; it is the same at two window sizes, with a zoom and under both drawing layers over 100-150 s of play (changes.md
202-206).

**The FPU's control word** (`src/LocoFix/fpu_word.cpp`, fix 202). The exe computes with the x87 FPU, whose control
word sets the precision of every float result. Its C runtime sets 53 bits at start (`crt_fpinit` 0x4569b0 ->
`_controlfp(_PC_53, _MCW_PC)`: 0x027f); no other code of the exe sets it, only `crt_ftol` and the math helpers put back
the word they found. `Graphics_InitDirectDraw` asks DirectDraw for `DDSCL_NORMAL` (8) in a window and
`DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT | DDSCL_EXCLUSIVE` (0x13) in full screen - neither `DDSCL_FPUSETUP` nor
`DDSCL_FPUPRESERVE` - and makes its Direct3D 7 device (0x414bdb) before any level. Direct3D 7 takes `DDSCL_FPUSETUP`
then ("assumed by default in DirectX 7", ddraw.h of the DirectX SDK): the device's creation sets the thread's word to
single precision, round to nearest, every exception masked - 0x007f - and leaves it so (Microsoft's documentation of
the flags and of `D3DCREATE_FPU_PRESERVE`; Wine's d3d8/d3d9 tests, run on Windows too, expect 0x7f after the creation
and no restore). So the missions were made and tested on 0x007f. dgVoodoo2 does the same (the test rig: 0x027f just
before its `CreateDevice`, 0x007f just after, unchanged to the end). LocoFixDraw, like Wine's ddraw, left 0x027f, and
the same seeded run parted between the two layers at frame 171 of mission 1. Now LocoFixDraw's `CreateDevice` does what
Direct3D 7 does (no change with `DDSCL_FPUPRESERVE`), and LocoFix puts 0x007f back for the game's logic at every turn of
the loop (`GameWorld_Run`, through its vtable slot) and before every level load when anything left another word, so an
outside layer cannot change the game's arithmetic either. The engine's drawing ran on the same word in 2003; LocoFix's
own code is compiled for SSE2 and does not use it. With it the two layers give the same record (changes.md 202).

**The lights** (`src/LocoFix/light_fill.cpp`, `light_textures.cpp`). A colour-box VID (class 0x80,
`ColorVid`, layer 8: lamps, fires, glows) draws its light with `Graphics_DrawLight(x, y, z, sizeX, sizeY,
colour)` (the object's screen position and height, the VID's box): nothing for a colour of 0 (`& 0xffffff`),
else half-sizes of 3/4 of the box rounded down to a multiple of 4 and at most 0x200, nothing when the box is
off the view; the scratch texture - the grey one or the rgb one, in turn (`g_lightBufferToggle` flips at
every call, also for the lights it skips) - locked for a rectangle of one texel per 4 x 4 screen pixels (up
to 256 x 256 texels from (0, 0)); per texel two depth samples, at the texel's corner and 3 px right and down,
the lower height `v` of the two (`depth >> 3` - 128) against the light's: `d = (v - z)²/4 + (v - k + dy)²·9/4
+ dx²` (`k` = 2z/3 + 8, `dx`, `dy` the texel's offset from the middle), brightness `256 - d / (w·h/500)`
clamped to 0..255, written as a byte into the P8 grey texture or as `grayColors[brightness]` into the 16-bit
rgb one; a texel whose both samples are off the view keeps what the texture had. Then unlocked and drawn over
the screen inset by one texel, blended `DESTCOLOR, ONE` (the screen times 1 + the light) at the light's depth,
z-tested. So a light brightens the ground and the sprites in front of the light's height, more where they are
low and near its middle, and the P8 and the 16-bit texture give it 256 and 32 levels of grey: with an odd
number of light calls a frame, each light changes texture from one frame to the next and its brightness
steps by a few levels with it (invisible in motion; it shows in pixel comparisons of a held frame).
The light's colour (`ColorVid_Draw` 0x44e980): with VID flag 0x800 (`P_Gamma`, OWN_COLOURS) the frame's colour shifted
by the object's own shift (or its army's) and the VID's, not by the map's light; without it the map's light (Graphics
+0xba0) is applied to it too, so such a light is dimmed at night as well. `P_DblLight` (0x800000) sets texture stage 0's
COLOROP to MODULATE2X (0x44e9bd): the light texture doubled, the screen times up to 1 + 2 x the light. Since the blend
multiplies the picture under the light, a light brightens only what still has colour: at night the map's light takes
nearly all of it from the ground and from every picture without its own colours (the template's GAMMA3 0x715131: red
-226, green -162, blue -98), so a light over the ground fades with the evening and is gone at night - the glow 311, the
lights of the missions alike, in the original game as in ours (the Discord report of 2026-12-10, "If time is set to
night in editor some lights may disappear"; seen in the rig on 2026-12-10 in play: 311 placed alone and a mod's linked
light shine by day, faint in the evening, gone at night; the editor shows it since it shows the time of day, changes
346). What stays lit at night is a picture with its own colours (the street lamp 158, which `daynight.lgc`'s
`ChangeFonarState` swaps with 157 by the light's strength - which the editor draws so since changes 495; the glowing
plant 216) and what a light falls on of such pictures.
Its cost under dgVoodoo was mostly not the fill but the reuse of the two textures: one locked again while
the GPU still draws it makes the next draw wait for the GPU and upload it (LocoFix fixes 54 and 55 in
`changes.md`).

**Shadows** (`src/LocoFix/shadow_stencil.cpp`). `SpriteVid_DrawShadow` (0x451df0) makes an object's shadow from
its frame's outline (up to 256 points: x, y and the height): a strip of triangles from the outline at its height
to its projection on the ground, x + 0.35 h, y - 0.7 h (the sun stands left of the viewer and in front, high). The
strip is drawn twice with the z test `GREATEREQUAL` against the hardware z-buffer, z writes off, no texture: its
faces toward the viewer (cull 3) in 0xa4a4a4 blended `ZERO, SRCCOLOR` (the picture x 0.643), then its faces away
(cull 2) in 0x8f8f8f blended `DESTCOLOR, ONE` (x 1.56). On ground inside the volume only the first passes the
test, so it ends x 0.643; a sprite standing in the volume (a trunk inside its own tree's shadow) can pass only the
second and ends x 1.56. It is a shadow volume that counts by multiplying the colour instead of a stencil, so two
volumes over one pixel make x 0.41 and an outline that winds over itself x 1.56. The x 1.56 is no light of the
scene: it is where the volume's arithmetic breaks, a sprite standing inside its own shadow or another's (the
trunks, the grass and the bushes under a tree's crown) lit up yellow-green, too bright (`BUGS.md` F41; LocoFix
takes it back, fix 136: with the original's look its strips are drawn again into a mask after the loop and only
the pixels where the faces away won are darkened back). Only the objects of layers 2 and 3 cast one (the loop goes
over those two lists, slot 4 of the object's VID): every sprite of the sprite classes; a decal (class 8) is an
object in the editor only - in play the engine paints it into the ground without a shadow. An invisible object
(flag 0x8000) cast its shadow anyway - the loop does not look at the flag; LocoFix leaves it out (`BUGS.md` F42).
The shadows are drawn in `Graphics_DrawScene` after layers 5-7, in their own loop (0x40f455 to 0x40f534), and the
next drawing sets its own blend (`Graphics_SetBlend` 0x40f000 always sets both factors; only `ALPHABLENDENABLE` is
remembered, in the flag 0x4000). LocoFix's choice of one shade draws the loop's strips into a mask instead and
darkens the picture once from it (fix 110 in `changes.md`), and never lightens (fix 136); it leaves the device as
the loop does: the blend `DESTCOLOR, ONE`, no texture, every other state it touches put back. The editor can bake
the same volumes into the ground's picture (fix 111, editor-ground.md "Shadows baked into the ground"); a marked
object's own shadow is then not drawn.

**LocoFixDraw, our own drawing layer** (`src/LocoFix/draw_layer.cpp`, `draw_ddraw.cpp`, `draw_device.cpp`, `draw_d3d11.cpp`,
`draw_backend.h`, `draw_shaders.hlsl`; work in progress). DirectDraw 7 and Direct3D 7 objects of our own, written
from scratch, given to the engine instead of dgVoodoo's when the launcher's Graphics list says "LocoFixDraw (test)"
(`GraphicsApi` 3, `options.cpp`): the exe's two DDRAW imports (`DirectDrawCreateEx` 0x47501c, `DirectDrawEnumerateExA`
0x475020) then point at LocoFix, and every call of the engine and of LocoFix lands in our objects. Without the
choice nothing of it is installed and dgVoodoo draws as before; changed in the launcher, it takes effect at its OK.
Every surface keeps its picture in memory in its own format (16-bit colour, P8, 16-bit depth). Its source colour key
comes from SetColorKey or, as DirectDraw takes it, from the description it is made with (`DDSD_CKSRCBLT`; until 471
only from SetColorKey, so the settings page's preview of the bar, `menu_version.cpp`, was keyed on black: its
transparent magenta showed as a line along the bar's top and its black pixels were left out). The render targets,
the video-memory z-buffer and the flip chain have their picture on the graphics card in 32-bit colour, as dgVoodoo
keeps it; their copy in memory is that picture cut to 16 bits, read back by a lock when the card drew since the last
one, and the unlock puts back only the 2 x 2 blocks of the pixels that changed, widened again ("Locks under
dgVoodoo" above); a Blt from such a picture into a 16-bit surface cuts the colours on the card. Any other surface
gets a copy on the card when the card needs it (a texture, the source of a copy into a render target), made again
from the part a lock or a copy changed; a 16-bit texture is widened to 32 bits there by repeating the top bits (kept
in 16 bits on the card it is sampled otherwise than under dgVoodoo: the held frames of mission 13 differed far more). The device turns each DrawPrimitive into one draw (a fan into a list of
the same triangles, Direct3D 7's pixel centres half a pixel off Direct3D 11's, up to four texture stages in one
pixel shader); the engine's depth goes into the z-buffer through a shader that writes v / 65535. Underneath is one
backend, Direct3D 11 at feature level 10.0 or better and WARP when no graphics card can (`draw_backend.h` is all
the objects use of it); d3d11.dll is loaded only then, and the shaders come compiled with the DLL
(`tools/build_locofix.py` runs the Windows SDK's fxc), so no shader compiler is needed at run time. The picture
goes to the game's window through a swap chain of the blit model (DXGI's DISCARD effect), presented at once;
`frame_limit.cpp` paces it as before. `LocoFix.log` says which device the layer got ("LocoFixDraw: Direct3D 11 on
graphics card: ..., feature level 11.0", or "WARP (software)"), and a method the layer does not do answers
DDERR_UNSUPPORTED with one line the first time. What the engine calls was measured with the census of
`draw_census.cpp` (test mode, `DrawCalls` = 1 in the game's key: every DirectDraw and Direct3D method counted with
the shape of its call - kinds of surface, flags, render states, primitives, vertex formats, each draw's states - into
`logs\draw_calls.txt` and `draw_frames.txt`). Test mode has helpers for comparing the two layers:
`LOCOFIX_TEST_FREEZE=<n>` takes the game's clock over when a test map has loaded - 16 ms a frame for n frames, then it
stands still (with `test_game.ps1 -Seed` two runs draw the same frame; at the load's own moment the engine draws no
ground yet) -, c40090 writes the picture the layer showed last in 32-bit colour to `Screens\layer_<n>.bmp`, c40091 its
z-buffer in grey, and `DrawLayerWarp` = 1 asks for WARP where a card is there. In full screen (`draw_window.cpp`) the screen's own mode is never changed: at SetDisplayMode the game's window becomes a
popup of its monitor's size, each Flip shows the mode's picture stretched to the largest rectangle of its proportions
(dgVoodoo's `FullscreenAttributes = fake`, `ScalingMode = stretched_ar`), a window procedure in front of all others maps
the mouse - WM_NCHITTEST, the mouse messages, the exe's GetCursorPos / SetCursorPos - from the window's pixels to the
mode's, and the cursor is held in the picture (ClipCursor) while the game is in front. The mode list is dgVoodoo's (its
classic modes up to the monitor's size and the monitor's own) with the usual wide modes that fit the monitor added, so a
window of 1600x900 can be chosen on a monitor that lists no such mode. Under Wine (10.0, WSL) the layer draws through
Wine's own d3d11 (wined3d).
What the layer answers at start, against dgVoodoo2 (the two `error.log`s of one level side by side): the exe asks
the DirectDraw object once for the first interface, `IDirectDraw` (`Graphics_InitDirectDraw` 0x414749, kept at
0x4a9d7c; on failure only "GRAPH: 0 Can't query interface" in `error.log`, the start goes on). Its one user is the
VID converter's DXT compression (`VidConverter_MakeSurface` 0x42a3c0: an `IDirectDraw::CreateSurface` of a 16-bit
system-memory surface, a DXT one, a `BltFast` between them that the driver compresses), taken only with the
converter's flag 0x800, which only `VidConverter_SaveVid`'s argument bit 8 sets - and its only caller,
`World_LoadVid` (0x421d2b, 0x421d40), passes 0: so the interface is never used in the game. The layer gives it an
`IDirectDraw` of its own (`draw_layer.h` `DirectDraw1`: the calls that make sense go to the DirectDraw 7 object,
surfaces are refused with a line in `LocoFix.log`), and reports `DDCAPS_GDI` as dgVoodoo2 does - without it
`Graphics_EnumDevice` (0x4143ea) marks the device "not GDI", which `Graphics_Init` only writes to `error.log`
("zm_nongdi") and clears again (0x40e056). The other differences are left as they are: the video memory figure
(512 MB against dgVoodoo2's 256 MB; read only for triple buffering, whose flag `Graphics_Init` clears), the z-buffer
formats (16-bit only; the engine picks the 16-bit one either way), the texture formats (no DXT, bump, luminance or
YUV: the engine asks for P8, R5G6B5, A4R4G4B4 and their fallbacks, and no shipped picture is DXT), no
`D3DTEXOPCAPS_DOTPRODUCT3` (the engine's flag 0x800 of `Graphics` is only written into the caps line of `error.log`;
the layer does not do the operation, so it does not claim it), the mode list (the wide modes that fit the monitor
added, above). A device the driver takes away (`DXGI_ERROR_DEVICE_REMOVED` / `_RESET` at a present: a driver update or
crash, the card taken out) is made again at the next present with every picture on the card, black; each surface sees
the device's new generation and uploads its copy in memory before its next use (`draw_d3d11.cpp` `recover`,
`draw_ddraw.cpp` `Surface::check_device`); when no device can be made the old one is kept - its calls do nothing - and
the next present a second later tries again. Test mode: c40092 takes the device as lost at the next present (the way
back on a sound card; a real removal cannot be made in the test rig), c40093 writes the window's picture as it goes
to the screen (`Screens\window_<n>.bmp`, stretched, the bars included), c40094 / c40095 / c40096 (test.cpp) resize the
game's window in turn to 800x600, 1600x900, 1280x1024 and 1024x768, minimise and restore it (either layer), and
`LOCOFIX_TEST_SCREEN` (`test_game.ps1 -TestScreen`) stands for a bigger monitor in the layer's mode list too, so a mode
bigger than the test rig's screen can be played full screen there, scaled down to the real monitor.

**The gateway of the drawing layers** (`src/LocoFix/draw_gateway.cpp`). One place decides who answers the exe's two
DDRAW imports: LocoFix puts its own functions into both import slots when it loads and decides at the game's first
DirectDraw call (the enumeration before the launcher), and again at the launcher's OK. The layers, as the launcher's
Graphics list shows them (`options.cpp`): **LocoFixDraw** first, the default; then every folder of `draw\` in the
game folder that holds a layer - its DLLs and `layer.ini` (`[layer]` `name` the list shows, `file` the DLL that
exports `DirectDrawCreateEx` and `DirectDrawEnumerateExA`, `note`; without one the folder's name and `DDraw.dll`);
a `DDraw.dll` beside the exe (not Windows' own: the exe's import loaded it); under Wine, Wine's own DirectDraw. An
outside layer's DLL is loaded by its full path when it is chosen, after the folder's other DLLs (dgVoodoo2's
`DDraw.dll` asks for `D3DImm.dll` by name, which then finds the loaded one), with the folder as the DLL directory;
the exe's static import still loads a `DDRAW.dll` at start - Windows' own when nothing lies beside the exe -, unused.
The choice is `DrawLayer` (text) in the game's key; without one (an install up to v0.2.14) the old `GraphicsApi`
stands for it: 1 or 2 (dgVoodoo2 on DirectX 11 / 12, which a player picked for a reason) is `draw\dgVoodoo\` when
it is there, its `OutputAPI` written into that folder's `dgVoodoo.conf`; 0 (Automatic, which every launcher's OK
saved), 3 or none is LocoFixDraw. The launcher's OK saves `DrawLayer` and, for an older LocoFix, `GraphicsApi` (3 for
LocoFixDraw, else 0). Picking another layer than LocoFixDraw says once that it is somebody else's program running
with the game's rights and that only LocoFixDraw is supported; the "?" beside the list opens the guide's "Other
drawing layers" (`draw_guide_url` of the pack: PRZEWODNIK.md for Polish, GUIDE.md otherwise). When LocoFixDraw can
make no Direct3D 11 device at all, not even WARP, it says so in `LocoFix.log` and in a message (not in test mode) and
the game draws through the first outside layer there is (a folder of `draw\`, the DLL beside the exe), else
Windows' own DirectDraw. `LocoFix.log` lists the layers found ("drawing layers: LocoFixDraw, draw\dgVoodoo, Windows'
own (the exe's DDRAW.dll: ...)") and names the one in use in the line problem reports quote, "drawing layer:
LocoFixDraw (OpenLocoland's own)" or "drawing layer: draw\dgVoodoo - ...DDraw.dll, somebody else's program (only
LocoFixDraw is supported), dgVoodoo2's"; the report's summary (`report.cpp`) has the exe's `DDRAW.dll`, the folders of
`draw\` with a `dgVoodoo.conf`'s settings and the launcher's choice. Setup carries no layer of anyone else (build.py:
an update moves the dgVoodoo2 of an install up to v0.2.14 into `draw\dgVoodoo\`, release.md "What Setup does").

**Adding dgVoodoo2 from the launcher** (`src/LocoFix/draw_voodoo.cpp`). The Graphics list's last line, "Picture or
stability problems? Try dgVoodoo2..." (the dropped list made as wide as it; left out while a dgVoodoo2 is listed already, in `draw\` or beside the exe - `draw_layer_has_dgvoodoo`), is no layer: picking it puts the list back on the layer it showed and opens a small window of three
steps for a player whose computer has trouble with LocoFixDraw - (1) "Open the page" opens dgVoodoo2's page in the
player's browser (`ShellExecute`; no network request of ours), (2) "Choose the zip..." (a file window that starts in
Downloads) or the zip dropped onto the window, (3) the zip is read: only its `MS\x86\DDraw.dll`, `MS\x86\D3DImm.dll`
and `dgVoodoo.conf` are unpacked (`zip_read.h` `read_zip` with a `want`, under any top folder), the two DLLs checked to
be 32-bit PE DLLs whose version resource names dgVoodoo, and written under OUR names into `draw\dgVoodoo\` - no path
of the zip is used for writing, nothing of it is run (the control panel stays in the zip). With them a `layer.ini`
(the name with the version of the DLL's FileDescription, "dgVoodoo 2.87.5", else of the author's zip name
`dgVoodoo2_87_5.zip`) and a `dgVoodoo.conf`: the zip's own with the settings OpenLocoland shipped up to v0.2.14 set in
it (the table `SETTINGS`, the values of `external/dgVoodoo2/dgVoodoo.conf` that build.md "Graphics and dgVoodoo"
explains), or those settings alone when the zip has none. The files go to `<name>.new` first and are moved over their
place only when all are written, so a folder that cannot be written stays as it was. A `draw\dgVoodoo\` holding
`DDraw.dll` or `D3DImm.dll` already is replaced only after a question, and then only those two and `layer.ini`: its
`dgVoodoo.conf` (the player's settings) and every other file stay. When the game started on that dgVoodoo2 (its DLLs
are loaded) the window says how to replace it instead. Then the gateway reads `draw\` again
(`draw_layer_relist`: a loaded layer keeps its DLL, the layer in use stays in use), the launcher lists the new layer
and picks it, and the window says in one sentence that it is somebody else's program, used at the player's own risk,
and how to go back. Its plain answers: not a zip; not dgVoodoo2's zip; only 64-bit files; a damaged zip; the folder
cannot be written (with Windows' words). `LocoFix.log` has a "dgVoodoo2 window: ..." line for each. We never carry,
host or download dgVoodoo2 (closed freeware with its own terms).

Our fixes that are tuned to dgVoodoo2's behaviour, and where each is active:

| fix | LocoFixDraw | dgVoodoo2 (in `draw\`, or beside the exe) | any other layer | why |
|---|---|---|---|---|
| the lock rule without a lock: fixes 58-61, 104, 106-108 (`minimap.cpp`, `layer10_lock.cpp`, `soft_overlay.cpp`, `editor_edit.cpp`) | on | on | off: the engine's own locks (`perf::g_unknown_lock_rule`, `perf.h`) | they reproduce dgVoodoo2's 2 x 2 write-back ("Locks under dgVoodoo"), which LocoFixDraw keeps to the pixel; another layer's rule is not known, and a real lock is right under any DirectDraw |
| fixes 54-57, 103, 105 (lights, depth, lists, script references) | on | on | on | plain DirectDraw / Direct3D 7 calls that draw what the engine draws; no layer's rule in them |
| lost surfaces (`lost_surfaces.cpp`, F22) | on, never fires (no surface is ever lost) | on | on | it answers what any DirectDraw reports (`DDERR_SURFACELOST`) |
| scaling of the logical screen (`screen_scaling.cpp`, `zoom_view.cpp`; fix 23) | on | on (with `Bilinear2DOperations = false` in its conf) | on | nearest Blt stretches and filtered quads of Direct3D 7 - right on any layer; dgVoodoo2's filtered Blts were the reason for fix 23 |
| `dgVoodoo.conf` (`options.cpp` up to v0.2.14: `OutputAPI` written at every start) | - | once, at the move of an old install (`draw_gateway.cpp`) | - | the conf belongs to dgVoodoo2's folder; the launcher no longer writes it |
| the windowed test skipped (`window.cpp`, 0x40d950) and the mode list (`resolutions.cpp`, `mode_list.cpp`) | on | on | on | they decide from the screen, not from the layer |

Worth knowing when changing it: `Graphics_Init` always clears the flags 0x10 (Windows
cursor drawn with GDI), 0x20 (software device) and 0x40 (triple buffering), so those paths
are dead code. Effects 4 (`OPEN_WINDOW`) and 8 (`SCALE_WINDOW`) have no drawing code;
6 (`PIXELAPPEAR`) and 7 (`LINESHIFT`) only stop `Graphics_EndScene` from presenting until
`Effect(0)`. Script `SetGraphDetail` (139) does nothing.

## Script machine

What `Script_Load`, the compiler (`Script_Compile` 0x4388e0 ... 0x43c6f0), the interpreter
(`Script_CallFunction` 0x43c940) and `Script_CallExtern` (0x43e5c0) show; structs `Script`,
`ScriptValue`, `ScriptSymbol` in `re/types.txt`.

**Loading.** `Level_Load` gives `Script_Load` the map's `lNN.lgc`. A file whose first dword
has a zero high byte is taken as precompiled (stack size, the values, code size, code); the
game ships only source, which `Script_Compile` turns into bytecode in one pass: a recursive
descent compiler working straight on the text (no token list). `Script_SkipSpace` is the
lexer: it skips comments, evaluates `#ifdef/#ifndef/#else/#endif` and expands `#define`
names in place; `#include "file"` is compiled where it stands. Errors go to the log as
`LOGIC '<text>' line <n>` with the source around them; almost every error then ends the
game (`exit(1)`, called where the compiler stands, deep in its recursion - the game window just
closes and the dated `error<date>.log` stays; a name declared nowhere, `Undeclared identifier`,
is one of them: the whole file is compiled at the load, so a slip in a function that runs late
ends the game at the start all the same). A few are only logged: a missing file (`Couldn't open`;
the level runs without a script), an `#ifdef` without `#endif` or an `#endif` without `#ifdef`.
One slip made no error at all: a call with its `)` missing (`Log("text";`) went round for ever in
the loop over the call's arguments - the game froze, or crashed past the code buffer for a script
function's call (`BUGS.md` F37; LocoFix ends that compile with the engine's own `Missing )`).
What the interpreter finds while the level runs - `Call unexisted function`, `Unknown extern
Function`, `this variable is not unit`, a `stack error` of values left over at the end of a statement,
an `if` or a `return` - is only logged, and the game goes on. One is fatal: a pop below the running
function's frame, which `Script_CallFunction` checks before every opcode - an extern declared with fewer
parameters than the engine takes pops the missing ones from below it -, logs `'pop, but not push'
stack error <n>` and ends the game with `exit(1)` (0x43d767). The editor compiles a map's script
before it runs or plays it, and LocoFix a custom map's before it loads outside the editor, with this
compiler and apart from the level; that stack error in a custom map starts the game again at the main
menu (`script_check.cpp`, editor.md "A script that does not compile").

**The code buffer.** `Script_Compile` writes the bytecode into one buffer of 0x3e800 = 256000 bytes (`crt_new`) at
`code[codeSize]`, from some 120 places of the compiler, none of which looks at the end; the size was checked only
after the whole compile (`byte code size` logged, the compile going on). So a script with more code wrote past the
buffer into the heap: a test map of 522328 bytes of code crashed the game in `ntdll` as it loaded, one of 1.2 MB
in the compiler itself. The largest seen in a real map is about 147000 bytes. LocoFix (`script_buffer.cpp`) gives
the compile 1 MB of pages of its own (`VirtualAlloc`), followed by 64 KB of address space reserved and never
committed: the compiler writes its code in order, so the first byte past the end faults there before anything is
overwritten, and a vectored handler (added after the crash log's, so it runs first) sends the compile to the
compiler's own error - `LOGIC '<file>' line <n>: 1048576 bytes of code at most - the script is larger` - and the
compiler's exit. On a check's thread (the editor's check, the custom maps' guard, the mods' scripts' checks) the hook
of exit ends only that thread, so the map is refused with that line and the game goes on; a level loaded without a
check ends the game as on any compile error. The two frees of the buffer (`Script_Compile` after the cut,
`Script_Release`) and the size test after the compile are patched with it; the code a script ends with is cut to its
size with `crt_new` as before, so the interpreter, demos and the `LoadScript` line are unchanged (the 20 missions'
lines identical, checked in the test rig on 2026-12-09, with the 522328-byte map loaded and played and the 1.2 MB one
refused).

**Common files a level may be given.** `gametact.lgc` (`game/maps/script/gametact.lgc.patch`) includes
`maps\script\wholes.lgc` and `maps\script\mods.lgc` on one line - an `#include` is a top-level item of the compiler,
not a line of its own, and `#ifdef` ... `#endif` are read anywhere between tokens - and its `GameTact()` calls
`WholesTact(); #ifdef MODS_TACT ModsTact(); #endif`, also on the line that was there: the line numbers the bytecode
carries (`0x19`) stay what they were. `mods.lgc` is shipped as a comment, so a level without mods' scripts compiles
to the same code as before; LocoFix gives the game another file in its place for a level that joins mods' scripts
(mods.md "A mod's script").

**Language** (as compiled, not as documented in the scripts): `int` and `string` variables
(`int x[5] = {..}`, `int *p`), functions `Name(int a, string b = "x") { ... }`, `extern
Name(params) <number>;`, `if/else`, `iff`, `while`, `do-while`, `for`, `break`, `goto` and
labels, `return`, `sizeof`, `'c'` and `0x` constants. A backslash in a string is not a path
separator: `"music\mus08.ogg"` reaches the game as `musicmus08.ogg` (the sound log says so),
so a path needs two - `"music\\mus08.ogg"` (`BUGS.md` F11). Expressions: unary `- ~ ! & ++ --`,
then `* / %`, then `+ -`, then one level for `>= >> > <= << < == !=`, then one level for
`^ && & || |` (left to right; `&&` and `||` always evaluate both sides). `?:` is rejected.
`iff (cond) body` runs the body the first time the condition is true and never again: the
interpreter overwrites the start of the statement with a jump past it.

**Values and variables.** The machine has one stack of 12-byte `ScriptValue`s (flags, int,
String). Every variable - global, function parameter or a variable declared in a function -
is a fixed slot at the bottom of that stack, numbered by the compiler; temporaries and call
frames go above them. So functions are not reentrant (a recursive call overwrites its own
parameters); names declared inside `{ }` go out of scope at the closing brace, their slots
stay. The whole script state is the stack: demos record it after loading the
level and restore it on playback. Flags: 1 string, 2 int, 4 array, 8 initialised, 0x10
object reference, 0x20 pointer, 0x40 not initialised.
An object value (0x10, a GameObject pointer - what the scripts call a unit) is no reference:
the object's `refCount` does not count it, and `Destroy` (the object's `Delete(1)`) frees the
memory at once, as an object's death does when its death animation ends (`Object_Update`). So
the engine clears the values instead: `Script_ObjectDeleted` sets every value of the stack that
holds the deleted object to the int 0, and `GetX(0)`, `Destroy(0)` and the other externs do
nothing with 0. In the original it ran only through `World_ObjectDeleted`, which units, regions and
menu frames call when they are deleted, and other objects only when something else still held them
(a goal, a command); a plain object - a building or decoration, a sprite - that only a script held
stayed in its variable after it was freed, and the next `GetX` read freed memory and the next
`Destroy` crashed. LocoFix (`script_refs.cpp`, `BUGS.md` F32) runs it after every object's
destructor, so a variable reads 0 once its object is gone, whatever the object - the same as the
original did for units.
Strings convert to numbers with `atoi` (or hex for "0x..."), + of two strings concatenates,
== and != compare strings by text, division by zero gives 0xfffffff.

**Calls from the engine.** `Level_Load` looks up the functions named `F<nvid>_<ANI>`,
`F<nvid>_DESTROY` and the engine events (`main`, `TrainNotAmmo`... `g_scriptEventNames`);
`World_CallScript` runs one through `Script_CallFunction(function, object, arg)`, which
stores object and arg in the function's first two parameters. The return value is 1 when
the script destroyed that object (`Destroy` on it), so the caller stops using it.

**Command stacks and the forms of an object.** Every object has a command stack (`GameObject.commands`,
+0x58: 16-byte entries act, var1, var2, var3) that a map saves and loads with it (`ACT_SAVE` / `ACT_RESTORE`;
`map_tool.py` shows it as the `commands` column, the bottom entry first). The stack runs from its top:
when an animation ends `Object_Update` takes the next entry - an act up to 16 is an animation (`ANI_...`,
9 the salute), the others go to `Object_Action` (`ACT_MOVE` 33 walks to a marker made at var1, var2, var3,
`ACT_PAUSE` 40, `ACT_STOP` 39, `ACT_CHANGE_VID` 62 makes the object another VID). `ACT_CYCLE_STACK` 71 n,
put at the bottom, makes the stack's count n + 1 again, so the n entries above it run once more: a
loop, and an entry above the n runs once at the start. The authors' editor wrote such loops into
the maps: l16's three polar rats (517, "goes up the hill") walk up the ice hill, `ACT_CHANGE_VID` into 518
("slides down the hill") or 519 ("on its belly"), slide down, salute, pause and turn back into 517; the
outro's 55 miner and 30 engineer robots on parade (74, 79) salute on the spot by theirs (`ACT_PAUSE` 0 +
Random(3000) once, then 33 salutes in a loop). A 517 with no stack
stands - its STAND animation is one frame. The other ways the game turns one VID into another, so that
the second is a form of the first and not an object of its own (the editor's palette leaves them out,
editor-ground.md "The palette's groups and search"): the DEATH animation's child in `objects.res`
(102 -> 103 the destroyed factory, 104 -> 105 the destroyed repair point, 157 / 158 -> 159 the broken
lamp, 265 -> 267 the dead fly nest), `ReplaceUnit` of a script (`daynight.lgc`: every lamp 151 becomes
157 by day or 158 by night when the level starts, and `ChangeFonarState` swaps 157 and 158 as the
light changes; l04 / l18: the crusher drums 143 -> 139 and the corkscrews 142 -> 147 once no tower
stands), `ACT_CHANGE_VID` of a handler (`F832_9` / `F833_9`: a click opens and closes the gear
pedestal, 832 <-> 833), a part the engine links to its host (the volcano 290's plug 531), and what a
generator or a script makes and removes itself (the generator 505's bears 511-513 - `F505_0` makes
511 + Random(3), so 514 never comes -, which rise out of the water and sink back, `bear`; the volcano's
eruption makes 530, the volcano without its plug, and 532; `scillas.lgc` the Scylla 253 on its stand
252, `pirates.lgc` the crusher drums 143 on their stand 144). 270, named a polar rat as 511-514, is the
same picture as 511 with its animation on the salute instead of OPEN, and nothing makes it.

**Bytecode.** One opcode byte, some with an operand. `<i32>` is a little-endian int;
jumps are relative to the position of their operand; `slot` is a stack slot number.

| Opcode | Operand | Meaning |
|---|---|---|
| 0x01 | i32 | push int |
| 0x02 | zero-terminated text | push string |
| 0x03 / 0x04 / 0x05 | | top = -top / ~top / !top |
| 0x06-0x17 | | pop right, apply to left: 06 `/`, 07 `%`, 08 `+`, 09 `-`, 0a `^`, 0b `\|`, 0c `&`, 0d `==`, 0e `\|\|`, 0f `>`, 10 `<`, 11 `>=`, 12 `<=`, 13 `*`, 14 `!=`, 15 `&&`, 16 `>>`, 17 `<<` |
| 0x18 | i32 | pop; jump when 0 (`if`, loop conditions); the stack is reset to the frame |
| 0x19 | i32 line | end of statement: reset the stack to the frame ("stack error" in the log when more than one value was left) |
| 0x1a | | pop |
| 0x1c | i32 | jump |
| 0x1d | i32 | `iff`: pop; jump when 0, otherwise turn the statement into a jump past it |
| 0x1e | i32 code offset | call a script function: push the frame base and the return address, new frame |
| 0x1f | | return: take the value on top (if any), drop the frame, pop the return address and the caller's frame base, push the value |
| 0x20 / 0x21 | slot | push variable, then ++ / -- it (x++, x--) |
| 0x22 / 0x23 | slot | ++ / -- the variable, then push it |
| 0x24 | slot | push variable (an array without an index pushes its slot number) |
| 0x25 | slot | push the slot number (`&x`) |
| 0x26 | slot | store the top into the variable (stays on the stack); a string variable with an index gets one character |
| 0x27 | slot, op byte | compound assignment `x op= top` with binary opcode op |
| 0x28 | | pop an index for the next variable opcode (`x[i]`; through the slot's value for pointers) |
| 0x41-0xfe | | engine function (extern) with this number: `Script_CallExtern` |

0x00, 0x1b and 0x29-0x40 are not used. Arguments of an extern are pushed in order; the
engine pops them (the last on top) and pushes the result - about 50 functions that return
nothing push nothing, so using one inside an expression reads whatever is on the stack.
The numbers and names are those of `maps\script\export.lgc`. `Script_CallExtern` implements
122 of them; each case carries a comment in `re/c` with the number, the declaration and what
the engine does (`c` lines in `symbols.csv`). Declared but not implemented ("Unknown
extern"): 81 `ReCalcGridZ`, the network functions 192-197, 210 `GetStatistics`, 211
`CalcStatistics`, 248 `PatrolEngineToPoints` - no shipped script calls them.

**LocoFix's own script functions** take numbers the engine does not implement: the hook of `Script_CallExtern`
(`restart.cpp`) answers them before the engine sees the call, so a number the engine implements is taken from every
script that calls the engine's function, whatever the script declared. `BriefingPages` had 212, the engine's
`TrainProperty`, from v0.2.14-beta.3 to beta.4 (issue 27): every train's speed, health and ammunition read 0, and
`TrainsTact` (`maps\script\trainstact.lgc`) sent every enemy train of the 19 missions that use it to ram the
nearest train of the player at once (no enemy repair point on the map: ammunition below 10 or health below 40 is
`ATA_CLASH`) or to a repair point (health below 70 is `ATA_REPAIR`). `tools\test_script_externs.py` (CI) checks the
numbers against the 122 cases of `re/symbols.csv`. The numbers `export.lgc` does not declare: 78, 91-95, 129, 149-151,
186-191, 198-209, 213-229, 232-238 (the opcodes end at 254) - all of them ours now, so 180, which it has only as a
commented-out `PrintText` and the engine does not implement, is `PlayerOrder` (the arrivals' runner: a player's own
order to a train it leads, `player_orders.cpp`, editor-mission.md "The player's order wins"), and 171, which it has
only as a commented-out `SetHpCoeff` (a script function of `obsolete.lgc` now), is `GetUnitWaterZ`, and 67, which it
has only as a commented-out `GetObject` and the engine does not implement, is `IsMine`; ours so far 78, 91-95, 129, 150, 186-187, 189-191 (the MULTIPLAYER page and the match, `lan.cpp`, `restart.cpp`; 78 `LanCopyCode`, the join code on the clipboard), 188 (`RepairPointFor`, the enemy's repair point, `repair_choice.cpp`, "The repair point a train goes to"), 198-209, 213-229 and 232-238 (150 `EntryTrain`, the arrivals' runner: a car on an entry's own track, `arrival_entry.cpp`; 219 `LanMap`; 218 `RemoveCar`, the arrivals' runner: a car taken away with the script's events off; 229 `ModScriptsStarted`, declared only in the mods' scripts' level file, mods.md "A mod's script"), and 210 and 211
(`EditorBriefing`, `CustomMapTitle`), which `export.lgc` declares as `GetStatistics` and `CalcStatistics` but the
engine does not implement; 95 `SetGoalsShown(int mode)` and 129 `SetGoal(int slot, int state, string text)` are the
goals' block (`goals_block.cpp`: a map's goals drawn at the top right in the objectives' font, white open, green met,
red failed; slots 0-3 to win, 4-7 to lose; mode 2 draws it), declared in the map's own script - both push nothing,
as `MessageText`, so a game without them only logs "Unknown extern" for each call and plays on. `script_safety.cpp` alone wraps the engine's own functions on purpose (`Exec`, the files,
the registry). Most of ours are declared in the one script that calls them; `GetModVid` (228, a mod's type's number by
its name, mods.md "A mod's type in a map's script") is for any map's script, so `export.lgc` declares it
(`game/maps/script/export.lgc.patch`), as it declares the engine's own - and so is `GetUnitWaterZ(int unit)` (171,
`water_depth.cpp`: the level of the highest light, dark or swamp water tile or 750 region over the unit's place, 0 none; the
drowning of an editor map, editor-mission.md "The water's depth") and `IsMine(int unit)` (67, `water_depth.cpp`: 1
for a mine - 86 or a mod's type that takes 86's script events, the editor's `is_mine` of `water_spared.h` -, else 0;
`gametact.lgc`'s drowning spares a mine by it, changes.md 488).

Quirks found on the way (to keep in mind for a rewrite - scripts may rely on them):
`AddUnitLimit` (249) uses army and value swapped; `TrainProperty` `PROP_FREE` always
returns 1 and leaves a value on the stack per busy car; `FEof` returns 16, not 1;
`CanMoveEngineTo`/`CanAttackEngine` (253/254) are stubs; `SetAutoReBirth` (247) does
nothing and `Exit` ignores its argument; `FirstSprite` looks only at layer 0; `FirstTrain`
clamps the army to 0-3; `GetVidData`/`SetVidData` accept 17 child entries, not the 32 the
comments of export.lgc promise; a positive `SetGamma` byte darkens, a negative one
brightens. Three of them are fixed by LocoFix: `Log` no longer uses its text as a printf
format, `Random(-1)` no longer divides by zero and `a % 0` no longer kills the process
(BUGS.md F6-F8).

**What a map's script may do.** The script language was made for the game's own missions and trusts them: its functions
reach outside the game (`Exec` 152 runs a program; `FCreate` 178, `FOpen` 176 - mode `r+t` - and `FWrite` 174 write any
file; `Save` 99 and `SaveDemo` 100 write a map or a demo anywhere; `SetReg` 183 and `DelReg` 184 write the registry, a hive
prefix too; `Load` 98, `MenuLoad` 102, `PlayMusicFile` 136, `PlayMovie` 142 open any path, a server's too), and the engine
takes numbers a script gives as its own pointers - a `FILE*` (`FWrite`, `FRead`, `FClose`, `FEof`), an object where one is
expected (`Script_PopObject`, `World_PopObject`), a stream or a text in an object's act (`ACT_SAVE` / `ACT_RESTORE` 80 / 81,
120, 122, 123, 200 through `Action`, `AddCommand`, `MenuAction`, `SetCommands`), an index of an array or a pointer
variable that nothing bounds (the interpreter's opcodes 0x20-0x27); its compiler copies an `#include` name into a fixed
buffer and loads a file that starts like compiled code as bytecode. A map is a script, a mod's script is joined to the
level's, and maps are shared.

What the game's own scripts and the editor's maps need was looked for in all of them (every edition's scripts, LocoFix's
patches, the example mods, players' maps; 2026-12-17): the one file a script writes is a map's high scores; `FOpen` only
reads; nothing calls `Save`, `SaveDemo` or `Exec`; the registry is written only in the Players key, 19 kinds of value, and
read only under `SOFTWARE\Gromada\`; no script names the pointer acts or forges a number for a file or an object; movies
and music are files of the game's folder; the main menu's own functions (LocoFix's starts of the editor, of a network
match, the custom maps page's import and delete) are called only by `maps\menu.map`. LocoFix allows that and no more
(`script_safety.cpp` through `restart.cpp`'s hook of `Script_CallExtern` and an outermost hook of the exe's `CreateFileA`;
the rules a pure header, `script_paths.h`, the disk's part `script_disk.h`, both tested by `tools/test_script_safety.py` in
CI; `world_script.h` for the objects):

- a script writes only a data file (no extension, or a text, data, table or log file) in the running map's own folder (the
  quick test's copy: the map it stands for too), or a map's high scores in `maps\`; the path is judged as Windows takes it,
  then the disk is asked through handles that stay open until the engine's own open of that file: the folder must be the
  one named, never a junction or a link; a file there is judged as itself and removed through that handle, and the file is
  made anew, so a second name of it keeps its content whatever the file system counts;
- `FOpen` reads every file inside the game's folder, always read-only - no device's name in it (a read of `CON` waits
  for ever); a text object's file (act 123, `CreateTextFromFile`: its text comes back to the script) the same;
  `FWrite`, `FRead`, `FClose`, `FEof` take only a file `FOpen` or `FCreate` gave; `GetEffectState` only an effect 0-15
  (it read an array of 16 by the script's number);
- a value that is no object is no object (`Script_PopObject`, `World_PopObject` give 0 for it, by its flags - the same on
  every computer); the pointer acts are refused at every door a script has (120 and 123 through `Action` and `MenuAction`
  only with the address of a script's own text, as export.lgc's `CreateText` gives it); an index outside the script's
  values becomes its first value (counted in `LocoFix.log`); a text's character is written only inside the text, and
  `charat` outside it gives 0;
- an object's act (`Action`, `AddCommand`, `MenuAction`, a `SetCommands` text): the act 0-255 and judged by its low byte, as
  the object's handlers take it; the argument the engine takes as an object (var1 of 32, 34, 74, 150-152, 158, var2 of 85)
  0 or a live object; the weapon slot of 92 / 93 0-9; `ACT_CYCLE_STACK` within the object's commands; act 74 to an
  engine (an order with its goal) var2 and var3 0 or points of the rail map (its goal and patrol point, which the route
  search reads through);
- an object's queued orders (`script_orders.cpp`): when an object ends, every order of every object that names it, in
  all of its stack's slots (`ACT_CYCLE_STACK` brings back those above the count), is dropped the engine's way (a
  damage keeps its damage, the one who did it 0), and an order is looked at again as it is taken to run - so an address
  a later object gets is never taken for the one that ended (only the objects whose stack got memory from
  `CommandList_Reserve`, the one place a stack gets it, are looked at - not every object of the world at the end of
  every shell); the slots a stack grows by are the empty command; act 71
  brings back only slots there are. An order with a goal that a script gives (act 74: the handlers release the goal's
  reference, which only the engine's own act 70 raised) raises it once; a `SetCommands` order first takes over the
  reference a destroyed holder's queued order left on that goal, so the game's reinforcement (`GetCommands` of the
  pirates' engine, its destruction, `SetCommands` of the new one) keeps the counts it had. `SetCommands` takes each
  command only when the objects and rail points it names are the ones its `GetCommands` text was written for (each
  object's serial, each point's place, kept with the text): else that command alone is left out, as the engine leaves
  out one whose target was deleted - by what happened in the game, the same on every computer of a match; a text no
  `GetCommands` wrote names no object and no point. An object being destroyed is not deleted again by a script its
  destruction runs (its destroy event: `Destroy`, `Genocide`, `ReplaceUnit`, act 134 pass it by), and reads as before
  until its destructor ends. `SetCommands` reads its text in place, as `GetCommands` writes it: each command's first
  character less 0x3c is its act, as the engine had it - the empty command (255, written as `;`) too, which the engine's
  own reading took for the command's end and so made two commands of; a stack goes through `GetCommands` and
  `SetCommands` whole;
- what the engine does with an act's numbers (`engine_acts.cpp`, 2026-12-18): act 62 (`ACT_CHANGE_VID`) only to a VID of
  the object's own kind or to none (the object's fields were read as the other kind's), act 60 of a rail only when no
  point of it goes from under a car, both checked again as a queued order runs; act 40 not with var2 -1 (its random part
  divides by var2 + 1); acts 132 / 133 (the map editor's undo: the object out of the world's lists and back) refused, as
  no script at hand gives them. An animation is 0-16 (`Object_SetAnimation` refused only those over 16; a negative one
  was read below the VID's tables); a class-7 car's ammo slot, its VID's link less 10 (a map's types or `SetVidData` 59
  set the link), is 0-9 or the store and the read are left out; `GetGroundZ`'s cell stays in the height grid (on a map
  whose size is no multiple of 8 the last column read the next row and the last row past the grid), and so do the
  cells of a class-7 footprint (`World_GetGroundZForVid`). A cursor type is 0-35 (`Cursor_SetCursor` read its table of
  36 Windows cursors by any number and kept it for `Cursor_Show`; `SetCursor` 113 hides the cursor for a negative one
  first, act 61 on the cursor gives any; the engine's own types are 0-30). A rail point freed (its last rail gone)
  first stops the trains whose goal or patrol point it is (the route search read the freed point; each engine looked
  at only while it lives), and a script's delete of a rail (`Destroy`, `Genocide`, `ReplaceUnit`, act 134) is refused
  when one of its points would go from under a car. A rail can still die under a car when its type has no broken rail
  to become (`Rail_Action` keeps a destroyed rail only when the type's death child is a rail; every stock rail has its
  pair, a map's types or `SetVidData` 75 may clear it): then a point with a car on it or on a link to it is kept, with
  its one reference, in the rail map, until no car is there (released at the next release of a point) or until the
  level's release (`level_types.cpp`'s hook of it) - never left in the rail map for the next level. A building's unit
  and act 35's unit get their maker's orders: each copied act 74 raises its goal's reference, as the original holds one (each copy released one it had not);
- an object a script gives is one only when the engine marked it so, it is no text, and it is one of the world's objects
  now (`live_objects.cpp`: from `Object_Construct` to the end of `Object_Destruct`, so an object's destroy event still
  reads it); the engine clears a deleted object from every script value, so the game's own scripts never meet the rule;
- the compiler and the interpreter (`script_bounds.cpp`): a call of a declared function compiles only when the function
  is one the game has with that many parameters (`script_externs_table.h`, made by `tools/script_externs_table.py` from
  `re/symbols.csv`, the game's export.lgc and LocoFix's own declarations - the compiler writes the function's number as
  an opcode, and its count decides what the call takes off the stack); an `#include`'s name is bounded where the
  compiler copies it (1023 characters) and judged where it opens the file (a path inside the game's folder, no device,
  260 characters); a `#define`'s text is put in front of the read position only within its buffer; each of these is the
  compiler's own error (error.log, the editor's message, the custom maps page's). An indexed access - an array's
  element, a pointer variable - stays within the script's own variables (the slots the compiler gave them); an index
  from one variable into another of the script's own goes on as before (the main menu's player page does it with
  `readnametext[i]`, a character write; LocoFix.log names such a variable). Above the variables lie each call's return
  position and the caller's stack count. Before every operation and every call of a game function the interpreter now
  has the values it takes above the call's frame. A call of a function that gives no value, used as a value, read the
  slot under the frame (the caller's return position): assigned (`x = f();`) that was all, and the script went on;
  taken by an operation that pops it (`"..." + itoa(f())`), it left the count under the frame, and the game stopped with
  `'pop, but not push' stack error` at the next operation (the December build's check of a custom map stopped the map
  before it loaded). Now the same value is taken as a copy and the script goes on, so the frame is never written. Each
  call's position and frame are kept in LocoFix's own memory and given back to the interpreter at its return (a run
  left without its returns takes its own with it); a compile's
  code is read through once (whole instructions, every jump and call to an instruction's start, every variable
  one of the script's), so the position stays inside the code. An array's size is 1 to 65536, the script's variables
  1048576 values in all (a size of 0 or below gave the array no slot of its own: its name was the next variable's);
- `Printf` takes one conversion of d i u x X c s that fits its value, a width and a precision of two digits at most, and
  makes at most 1024 characters (`Log` was bounded before: `script_log.cpp`, `report.cpp`); `AddUnitLimit`'s army (its
  last number, as the engine takes it) 0-3 or 255; `Save`, `SaveDemo` and `Exec` do nothing but `Exec` of a web address alone,
  which asks the player first ("A link from the map", No the default; `[Editor] LinkTitle` / `LinkAsk`);
- the registry: written only in the Players key, those values, a text of at most 256 characters; read only under
  `SOFTWARE\Gromada\` - nothing the launcher or LocoFix reads to choose what to load, start or open is within reach;
- the game opens no other computer's path and no device (by a device's name in any part of the path, too) through its
  `CreateFileA` (an `#include`, a text object's or a behaviour's file, a picture named in a map), but inside the game's own
  folder when that is on a share; a script that starts like compiled code is not opened (the compile fails as for a
  missing file: a custom map is refused before it loads); music and movies only from the game's folder; the ground image
  a map names is no other computer's for LocoFix either (the editor's and the custom maps page's looks at it); `Load`
  and `MenuLoad` load only a file inside the game's folder (the menu, the missions, custom maps and campaigns load
  `maps\...`);
- a string variable's initial text (`string s = "..."`) of over 4000 characters is the compiler's error (it was read into
  about 4 KB of the compiler's own stack);
- the main menu's own functions (the editor's start, the custom maps' import and delete, HOST GAME / JOIN GAME's fields,
  state, texts, maps, start and report) only from `maps\menu.map`, and a map's name given to the editor's start without a
  quote;
- the editor's and the main menu's Import take only a map's kinds of file into its folder - the map, its script and
  lists, tables, texts, pictures, sounds, its waters, music (`.ogg`) and data (`.dat`, `.csv`); no film (`.avi`,
  `.wmv`), no log, nothing that runs - plain names, within the limits of the mods' zips (`mods_zips.h`; a zip in `mods\`
  the same: a file unpacks to at most the size its zip declares, each file's packed data is near that size and all of
  them lie in the zip once); a system's leftovers - `desktop.ini` (a folder's look, which may name another computer's
  icon), `Thumbs.db`, a Mac's `__MACOSX` and `._` files - are left out; and say "Maps contain scripts. Install only maps
  from people you trust." in their own message and the editor's status line (`ImportTrust`);
- DEP for every run (it was the network game's only; `LOCOFIX_NODEP=1` leaves it off);
- a mod's script is held to the same, and calls none of the functions that write or reach outside: they leave its
  script out as it is read (mods.md "A mod's script"), its text read as the engine reads it (`mod_scripts.h` lex: `/*/`
  is a whole comment, `'\'` one character, a text goes on over a line's end) - so no call hides from the check in what
  only the check took for a comment or a text.

Each refusal is a `script safety:` line in `logs\LocoFix.log` (`script bounds:` and `script orders:` for the
interpreter's and the orders' checks); the script goes on as with a file that is not there. This is no sandbox: the ways
out that are known are closed, but the script machine and the engine behind it are not proven, and what an object of the
game does with what a script may still give it - numbers, texts, objects it was given - is the engine's own code. A map
can still make the game hang (a loop that never ends) or crash it (what remains is listed in changes.md, item 366).
Before 2026-12-17 a map could write any file inside the game's folder, set any value under `SOFTWARE\Gromada\`, open a
server's path, and hand the engine numbers as pointers.

**A level's changes to the types** (`level_types.cpp`, BUGS.md F56). `SetVidData` (163) writes into the type, the record every
object of the VID reads: 1 maxHp, 18-21 an army's colour (the type's `SetGamma`, which paints that army's palette of the
picture), 26 the ammo, 38-45 the armies' hp, 48 speed, 49 the weapon's lifeTime (and `needsTimer` of every type with that
weapon), 50 detectRange, 51 aim, 52 an exchange of two types (`World_ExchangeVids`), 54 moveMask, 55 buildTime, 56
hidden, 57 notCreateAsChild, 58 frameSpeed, 59 the link, 60-76 the children, 92-108 their counts, 124 damage; 29-33
the kill counters. The types are loaded once, from `objects.res` (the mods merged into it), and `Level_Release` puts
back only the counters (`Vid_ResetCounters`: live and killed objects, `maxHpArmy` = maxHp): the rest stayed for every
later level of that game. The missions make the same calls on every level - `InitDefault` gives the units and the flags
their colours (`SetArmyGamma`), the difficulty's hp (`SetHpCoeff`, armies 0, 1 and 3) and clears the rain's children of
750 and 752 that `daynight.lgc` set; `fly.lgc` gives the flies their speed each time it starts; the menu and the logo set
nothing - so no mission leans on a change carried over, and the original never showed it. Since 2026-12-10 LocoFix
keeps those values of every type and the weapons' records at the first release (`Level_Load` releases before every
level, the first one too, before any map or script) and puts back what differs at each release after it, before the
next map and its script load: the colours through the type's `SetGamma` (so the palettes are painted again, and
`army_colours.cpp` keeps the shared pictures' owners), an exchange undone, the weapons' records copied back; a line
`level types: <n> changed by the level, back as objects.res made them - <what> <how many>; VIDs ...` says what. The
editor gives a held level its armies' colours again after the load (editor-ground.md "The armies' colours"), and
the state bar hides its types at every release (`status_bar.cpp`), so both are the same at each release as at the
first. Both machines of a network match load the same `objects.res`, so the types are the same on both.

## Support library

The small pieces the rest of the engine is built on: the `String`, the error log and the CRC32.
Functions `String_*` (0x4187f0-0x427080) and `Log_*` (0x425bf0-0x426330), `CRC32_Update`; struct
`Log` in `re/types.txt`.

**String** is not a class but an owning `char*`: a function that makes text returns a `String`
(through a `char**` parameter or the hidden result), the empty string is the shared static at
0x4a9d6c (never a NULL), and `String_Destruct` (0x408860) frees it unless it is that static.
`String_Assign` (0x4264c0, from another `String`), `String_AssignCStr` (0x426540), `String_Append`
(0x4265b0), `String_AppendCStr` (0x426660), `String_Format` (0x426930, `sprintf` through a 4 KB
stack buffer), `String_LoadFile` (0x426830, a whole file at once), `String_ReadLine` (0x426790, a
line through the `File` class) and `String_ReadFileLine` (0x426710, from a `FILE*`) fill it. Text is cut with
`String_BeforeSubstring` (0x426da0), `String_AfterSubstring` (0x426e30), `String_BeforeLast`
(0x426f00) and `String_AfterLastSubstring` (0x426fa0); the script compiler trims `" \n\r\t"` off
every line with `String_TrimRight` (0x426c20), and `String_Replace` (0x426c60) turns the colons of a
time into h, m and s for the log and screenshot names. `String_Concat` (0x426450) allocates a + b;
its three wrappers differ in where the two operands come from (a register or the stack):
`String_ConcatStringString` (0x4187f0), `String_ConcatStringCStr` (0x418820) and
`String_ConcatCStrString` (0x418850).

**The error log** is one object, `g_log`, created by `Log_Construct` (0x425bf0) in `World_Construct`:
a struct `Log` (vtable 0x475758, 0x40c bytes) with the window for error boxes (+0x04), the `FILE*`
(+0x08) and the path of this run (+0x0c). The game passes 1, so it opens
`logs\error<YYYY-MM-DD HHhMMmSS>.log` for writing (`String_LocalTime`/`String_LocalDate`, the colons
of the time replaced with h and m); when the `logs` directory is missing - the Steam game has
none; ours has it, see "Logs" - the open fails and the `logs\` prefix is dropped, so the file
lands next to the exe. `Log_Destruct` (0x425ea0) closes it and renames it to `logs\error.log`
(`error.log` without the folder), which is why the last run is always `error.log` and a crashed
one keeps its dated name. The first line is
`----< date time >----< path of the exe >----`. `Log_Write` (0x426080) appends a formatted line;
`Log_Error` (0x426140) writes `!!!ERROR <time>!!!` + the caller's message (its `format` and the
variadic arguments, e.g. `RES '%s' '%.4s'`) + a category picked by `code` from 15 fixed texts
(`0x%X Invalid %s`, filled with the value and the text), and its wrappers
name the module - `Graphics_LogError`, `World_MapError`, `Vid_Error`, `GameObject_LogError`;
`Log_ShowError` (0x425f70) also shows a MessageBoxA "Error" (a level that can not be loaded);
`Log_Overwrite` (0x426000) writes a progress line that the next write replaces; `Log_Fatal`
(0x4260e0) writes, closes and exits with code 1 (out of memory).

**CRC32** (`CRC32_Update`, 0x426400, table `g_crc32Table` at 0x47e0b4) is the checksum the VID
converter (0x428000) computes over the image data, two bytes per step.

**`File`** (vtable 0x47575c, struct `File`) is the engine's file stream: two fields (the vtable and a
`FILE*` at +4) and two virtuals, `File_Read` (0x4277d0, `fread`) and `File_Write` (0x427800,
`fwrite`), which return the number of bytes that could *not* be transferred - a caller tests for 0.
`String_ReadLine` and the script compiler read their text through it; `String_LoadFile` keeps one on
the stack only as a guard that closes the file if something throws.

**The ini file and the registry.** The game reads `strings.ini` (the String `g_stringsIni`, 0x4a9d34)
with `IniFile_GetString` (0x427520, `GetPrivateProfileStringA` into a 4 KB buffer, with `{section:key}`
references expanded into each other) and `IniFile_GetInt` (0x427500, `GetPrivateProfileIntA`).
`Registry_ParsePath` (0x427340) turns `HKEY_LOCAL_MACHINE\Software\...` into the hive handle
(0x80000002) and the rest of the path, which `Registry_ReadInt`/`Registry_WriteInt`
(0x436340/0x436490) then use. `String_ToWide` (0x4274c0, `MultiByteToWideChar`) and `String_Init`
(0x4274e0) are the small helpers of that area; `String_AddToNumber` (0x427080) adds a delta to the
number at the end of a String keeping the zero padding, which is how a picture finds the next
numbered file.

## Pictures and animations

What `Picture*` (0x412e50-0x4294c0), the implementations (`PictureImpl_*`, `PictureTga_*`,
`PictureBmp_*`, `PictureFlic_*`, `PictureZ_*`, 0x4277b0-0x429880) and the `VidConverter` (0x4223f0,
0x429ad0-0x42cb00) show; structs `Picture`, `PictureImpl`, `VidConverter` in `re/types.txt`.

**`Picture`** is a wrapper of three fields (vtable 0x475410): the implementation pointer at +4 and the
format type at +8. `Picture_Construct` (0x429480) makes an empty one (the implementation is 0x42c
bytes, vtable 0x4757a8), `Picture_Create` (0x4293d0) one with a size and a pixel format (24-bit for a
format 1 or 2, 16-bit for 5) and `Picture_Load` (0x4294c0, wrapper slot 3) one for a file: the
extension picks the class - `.tga`/`.TGA` (1), `.bmp`/`.BMP` (2), `.flc`/`.FLC` (3), `.z`/`.Z` (5) -
and anything else is a plain picture of type 0 that logs `!!!ERROR!!!PICTURE '<name>' - Unknown format`.
The other wrapper slots are `Picture_NextFrame` (0x413160) and `Picture_Rewind` (0x413170), which
forward to the implementation, and `Picture_Delete` (0x413180).

**`PictureImpl`** is an encoded file with a palette and exactly one decoded frame: `frames`, `frame`,
`frameTime` (ms per frame, 71 unless the file says otherwise), `width`, `height`, `bytesPerPixel`
(1 palette, 2 = 16-bit 555, 3 = 24-bit, 4 = 32-bit), the name String, the `FILE*`, the 256-entry
palette at +0x24, the frame buffer at +0x424 and the file offset of the frame data at +0x428. The five
virtuals are 0 delete, 1 next frame, 2 rewind, 3 open, 4 free; the format classes override 0, 1 and 3.
`PictureImpl_SetSize` (0x4278f0) allocates the zeroed buffer and `PictureImpl_Free` (0x427990)
releases it and closes the file. The pixel accessors are `PictureImpl_GetColor` (0x427e80) and
`PictureImpl_SetColor` (0x427d80), which honour the depth (the 8-bit pictures through the palette, the
16-bit ones in 555), and the raw `PictureImpl_GetPixel` (0x427bf0) and `PictureImpl_SetPixel`
(0x427ca0); a pixel outside the picture is read as transparent (0xff000000).

**Three ways to animate.** The `.flc`/`.FLC` class is an Autodesk FLIC player: `PictureFlic_Open`
(0x428140) checks the 0xAF11 (FLI) and 0xAF12 (FLC) magic, takes the size, the frame count and the
delay from the header (an FLI speed is in jiffies, so *1000/70 ms; an FLC one is already in ms) and
`PictureFlic_ReadFrame` (0x428250) decodes one frame chunk. The `.tga` and `.bmp` classes get their
animation from the file name: when it ends with a digit, `PictureTga_Open` (0x4289e0) and
`PictureBmp_Open` (0x428ec0) count the following numbered files (`name1.tga`, `name2.tga`, ...), so a
series of single screen grabs plays as an animation. The `.z`/`.Z` class reads Locoland's own 16-bit
`ZBuf` format - a 16-byte header with the magic 0x6675425a ("ZBuf"), then RLE frames decoded by
`PictureZ_ReadFrame` (0x429290).

**Linked parts and their frames** (`src/LocoFix/linked_phase.cpp`; mods.md "A part in step with its parent"). An
object's start: `Object_Construct` (0x4457e0) sets `updateTime` to the game's time less `rand() % (frameSpeed + 1)`,
picks the first animation (`BIRTH` when the VID has one and no level is loading, else `STAND`, `DEATH` for a VID with
no `STAND`) and, when that is `STAND` with more than one frame, starts it on `rand() % frames` - both `rand()` calls left
out for a VID with flag 0x1000000 (`P_OnePhase`: `updateTime` = the game's time, the first frame). `Region_Draw`
(0x435770) reads the same bit: a region draws its VID as tiles, each a frame further on, all on one frame with it. Then,
still in the constructor, `Object_CreateLinked` (0x44aaf0) makes the VID's link (`Vid.link`, unless the link VID has
`notCreateAsChild`) through the world's `CreateObject` with no parent - a constructor of its own, so a random start of
its own - at the link offset turned by the parent's direction, links it (`Object_SetLink`: the parent's `link`, the
part's `uplink`) and gives it the parent's army. It is called again by `ACT_CHANGE_VID` (62, after the new VID's
animation 0, frame 0; the old VID's parts deleted before, `Object_DeleteLinkedOfVid` - the new part is a new object,
which a parent hidden by act 98 hides with it since LocoFix, BUGS.md F63; act 62 sets the parent's direction to 0
around the call and turns it back after, so the part faced 0 - LocoFix makes it with the parent's direction, F64) and
by act 86 (the repair point: a part lost is made again). A map saves no part (formats.md
"Map": objects with an `uplink` are skipped) and no frame: a load constructs every object anew from the seeded `rand()`,
its parts with it. The frames then move by one clock: `Object_Update` moves an object's frame one on in a step where the
game's time passes a multiple of its VID's `frameSpeed` (`g_gameTime - g_gameTime % frameSpeed > g_prevGameTime`; never
in the step it was made, `createTime`), whatever its `updateTime` - so two objects of one `frameSpeed` stay as many frames
apart as they started, for good; `updateTime` only counts `timer` and `lifeTime` down. A Primitive (class 6) is the
exception: `Primitive_Update` -> `Object_AdvanceFrame` moves on once `frameSpeed` ms have passed since its own
`updateTime`. A part's frame is otherwise its own business: it is updated as any object (only `Move` is skipped for an
object with an `uplink`); `Object_SetDirection` keeps the frame's place in the animation when either turns and turns
the part with the parent (unless the part turns by itself, `rotateSpeed`); `Object_SetAnimation` passes a new animation
on to a part whose VID is the parent's link, has no weapon, no 0x1000 and is not firing - and `DEATH` / 16 always - both
starting on their first frame. With an empty command stack an animation after `STAND` other than `STAND_OPEN` (6-9,
11-14) ends in `ACT_NEXT_COMMAND` (0x82), which sets `STAND` again for a thing standing still: those play once; 0-5
and 10 loop. LocoFix's hook at `Object_CreateLinked`'s entry lets the engine make the part and then, for a part type a
mod gave `syncWithParent`, puts its frame as far into its animation as the parent's is (modulo its count) and its
`updateTime` on the parent's; the part's `rand()` calls are made as before.

**Frozen animations** (`src/LocoFix/frozen.cpp`; GitHub issue #21, idea 4). An object's frame moves in
`Object_Update` (0x446700): on every `frameSpeed` tick of its VID the frame goes one on and wraps from
`lastFrame` to `firstFrame`, and only `Object_SetAnimation` and `Object_SetDirection` set that range, from the
VID's per-animation tables (`animFirstFrame[ani]` + the direction's index x `animFrameCount[ani]`); the
primitives' update (`Primitive_Update`, a jump to `Object_AdvanceFrame` 0x44b4b0) does the same. So the
engine has no hold of one object's frame: a script's `Action(unit, ANI_...)` holds an animation, not a frame,
and `SetVidData(nvid, VID_FRAME_SPEED, ...)` slows every object of the VID; a map's own VID (OBJ) with a
one-frame STAND would hold it without our code, but the object would be another VID for the scripts (its
`F<nvid>_DESTROY`, the counts of a VID) and for the editor. The hold is therefore a command of the object's own
stack, saved with the map as the red semaphore's `10,0,0,0` is (MAP_RULES.md 7): `170,<frame>,<animation>,
2054124102` (ACT 170 is no act of the engine's; the last number "Froz", 0x7a6f7246). It stays at the bottom
of the stack - `Level_Save` writes it (ACT_SAVE), a load reads it back - and while the object has it and shows
that animation, LocoFix's hook at `Object_Update`'s entry puts `frame`, `firstFrame` and `lastFrame` on the held
frame of the object's direction and lets the update run with the object's `createTime` set to the game's
time: the engine's own "nothing more this tick" of an object's first tick, after its movement and the
children it puts out on a timer (the generators' children with flag 0x80) and before the frame, the
animation's children, script and sound of its first frame, the timer and the command stack - none of which a
standing picture should repeat (with `firstFrame` = `frame` every tick they would come every 71 ms instead of
once a cycle). Only for a VID that does not move (`Vid.canMove` 0, whose `Move` does nothing), below
ANI_DEATH; the hook at `Object_AdvanceFrame` leaves a primitive's frame where it is held. Any other animation
runs as before: a frozen windmill shot to pieces dies as any - its DEATH child, which for the windmill 173 and the wind pump 172 is a new windmill or pump in its place (the authors' way of keeping them), comes and moves, not held. When a level is loaded
(`frozen_level_loaded`, after `Level_Load`) every held object shows its frame at once, for the editor's held
level, which runs no update. Without LocoFix the engine takes the command at the end of the animation's
first cycle as any command, logs an act it does not have (`Object_Action`) and the object moves as before.
`LocoFix.log` says for each object with the command whether its first tick after a load held it, and when that
changes ("frozen: VID 173 at 400,450 held - animation 0, ..."). Checked in the test rig (a meadow at level 150, two
windmills 173, one frozen on frame 2 of 6 with FRAME: - +): in Run the level and in the played map the frozen
one's pixels are the same from second to second while the other's change; saved and loaded in the editor it shows
the same frame, pixel for pixel; in play a script line's `AskPlace(173, ...)` at its place gives it back (it still
takes its place) and `Action(u, ACT_DAMAGE, 1000)` at 40 s kills it - "NOT held - animation 15", and its DEATH
child, a new windmill, turns.

**Screenshots** are TGAs: Shift+F9 (AppAccel's only entry without Alt: flags 0x87, key 0x78) is menu
command 40023, which `GameWindow_WndProc` handles with `Graphics_SaveScreenshot` (0x40f8c0) for the
whole screen. It builds a 24-bit `Picture` of the screen's size, copies the back buffer into it pixel
by pixel with `Picture_SetColor` (0x413120; black outside the view rectangle), and writes it with
`PictureImpl_SaveTga` (0x4279d0) to `Screens\<yyyy-mm-dd> <hh>h<mm>m<ss>.tga` - an 18-byte header, the
rows from the bottom up, 24-bit (32-bit with alpha for a 4-byte picture) and no colour map; two in the
same second are one file. Under the zoom view the picture is the window-sized final one
(`zoom_view.cpp` `save_screenshot`). The engine reads and writes a 3-byte pixel as a 4-byte word, which
for the last pixel reaches a byte past the buffer: at 1680 x 1050 that byte was on a page that is not
there and the screenshot ended the game (BUGS.md F71); `picture_buffer.cpp` gives every picture's
buffer 3 bytes more. In the test rig the files are whole at 1024 x 768, 1280 x 1024, 1680 x 1050 and
1920 x 1080 (`width * height * 3 + 18` bytes).

**The VID converter** (0x4223f0, vtable 0x4756bc, 0x430 bytes) turns pictures into the `.vid`
resources of the game: it holds up to three `Picture`s (the image, a second one for the colour box or
the alpha, a third one for the shadow/Z data), the palette at +0x28, an index map at +0x428 and the
HEAD flags at +0x42c. `VidConverter_Load` (0x4298e0) opens them, `VidConverter_GetColor` (0x429c10),
`VidConverter_GetAlpha` (0x429d40) and `VidConverter_GetShadow` (0x429db0) read one pixel of the
combination, `VidConverter_Checksum` (0x429af0) is the CRC32 that lets repeated frames be written
once and `VidConverter_GetBounds` (0x42a200) the box of the drawn part. `VidConverter_SaveVid`
(0x42cbd0) writes the HEAD record and picks a writer by the flags: `VidConverter_WriteColorVid`
(0x42caa0) for the 2x2 colour boxes, `VidConverter_WriteGroundVid` (0x42a7a0) for the 256x256 texture
tiles of a ground image (each tile becomes a DirectDraw surface through `VidConverter_MakeSurface`,
0x42a3c0) and `VidConverter_WriteSpriteVid` (0x42c4f0) for the sprites - an optional `PAL ` record (the
256-entry palette built by `VidConverter_BuildPalette`, 0x42bca0) and one `DATA` record per frame with
the RLE runs, the shadow points (`VidConverter_BuildShadowPoints`, 0x42b670) and the bounding box. The
errors of the picture classes go through `Picture_LogError` (0x42c470) as `PICTURE '<name>'`.

**A run of no pixels** (LocoFix `sprite_runs.cpp`, `BUGS.md` F46). A sprite's row is runs of a byte skip, a byte count
and the count's pixels ([formats.md](formats.md) "objects.res"); a run whose count is 0 is a gap only - the game's
encoder writes a skip over 255 as (255, 0) runs, and some modders' exporters end every row with one that skips to the
picture's width. `SpriteVid_Draw` (0x450f10) draws the kind with a height for each pixel (imageFlags 1 | 4 | 8, the
game's own sprites) with a loop that tests the count only after its first pixel (`dec [ebp-10h]` / `jg` at 0x4516c8
for a run the view does not cut, 0x451907 for one inside the view's edges; `SpriteVid32_Draw` the same at 0x450788 and
0x4509c7), so the original drew one pixel for a run of 0: at the end of its skip, its height the two bytes after the
run's head and its colour the palette entry of the first of them. After a row's last run that is the row's end, 0 -
black, 128 below the object -, after a (255, 0) the next run's head. The pixel goes through the depth test as any, so
it shows where it is above what is drawn there. The engine's other kinds of sprite, its spans
(`Vid_BlendSpanDepth16`, also in `SpriteVid_DrawIntoTile`) and `SpriteVid_MarkGroundHeight` test the count before the
first pixel; the three loops of the depth kind for a run the view's edge cuts get a count above 0 from their own
tests. LocoFix leaves the loop out for a run of 0 (a stub in place of the `mov ecx,[g_drawDepth]` before each of the
four loops); test command 40097 gives the engine's own way back, so the same held frame is taken both ways.

**Compressed frames.** A `.vid` whose HEAD flags carry bit 0x100 is stored arithmetic-coded. The
loader builds an `ImageCodec` object - 0x2808 bytes: a vtable, a mode and 256 frequency models - and
gives it to `ResFile_ReadPacked` (0x436a10), which calls the codec through its vtable slot +0x20;
the converters give one to `ResFile_WritePacked` (0x436a60, slot +0x1c). The class has nine virtuals:
the base vtable 0x475830 (its Encode and Decode are `_purecall`), the real one 0x47580c with
`ImageCodec_Init` (0x403790, the default frequencies of the 256 models), `ImageCodec_Encode`
(0x4037b0) and `ImageCodec_Decode` (0x403900). Records shorter than 10 bytes are copied as they are;
otherwise symbol 0x100 ends the record (the decoder logs `!!!ERROR!!! decode` and exits when the
output would overflow). The mode says how the bytes lie in the buffer and comes from the HEAD flags
(0x800 chooses 1): 2, the usual `.vid` layout, takes the even byte positions first and then the odd
ones.

**The coder** is a range coder: `RangeCoder_StartEncode` (0x402fd0), `RangeCoder_EncodeSymbol`
(0x403010), `RangeCoder_DoneEncode` (0x403120) and, for reading, `RangeCoder_StartDecode` (0x4032e0),
`RangeCoder_DecodeFreq` (0x403340) and `RangeCoder_DecodeUpdate` (0x4033c0). Intervals are 12 bits
wide (1 << 12) and `low` is kept in the shape of a positive float: bits 23-30 are the next byte to
write, bits 0-22 the precision, so a step normalises by writing that byte and shifting `low` and
`range` left, passing carries on as runs of 0xff (0x00 for a borrow). The first byte of a stream is
always 0 (`ImageCodec_Encode` starts the coder with the pending byte 0 and `RangeCoder_StartDecode`
refuses a stream that starts with anything else).

**The model** (`RangeCoderModel_*`, 0x403400-0x403760) has 257 symbols (0-255 and the end marker), a
frequency table, a cumulative table and an index for the decoder's binary search
(`RangeCoderModel_GetSymbol`); it rescales itself (`RangeCoderModel_Update`) once the symbols have
been counted `totalFreq` times - every frequency is halved, the total doubles up to 2000 and the
rounding error is spread over the next updates. One model per value of the *previous* byte makes the
coding context-sensitive, and `ImageCodec` keeps those 256 models in one array (built by the CRT
vector constructor iterator from `RangeCoderModel_Construct` and `RangeCoderModel_Destruct`).

**Shared pictures and the armies' colours** (LocoFix `army_colours.cpp`, `BUGS.md` F36). An army's colour is
a shift of a sprite's palette (`Gamma`: darken and brighten per byte), given per VID and army by the script
(`SetVid(nvid, VID_GAMMA + army, value)`, `Gamma_FromScriptInt`; editor-ground.md "The armies' colours").
`SpriteVid_SetGamma` (Vid vtable slot 7) for army 0-3 keeps it in the VID's `armyGamma[army]` (+0x398) and
paints palette `army` of the picture's data from the original palette, combined with the map's light (the
first such call grows the data by three palettes and sets imageFlags 0x400 on every VID sharing the
picture). VIDs with the same image file share that data (`World_LoadVid` clones the picture into the
`nextShared` ring, +0x408): the sharers in `objects.res` that touch the armies are 015wheel (15 20 25 27 30
62 75 80 82 90, the carriages' wheels), 026 (26 28), 040 (40 43), 041 (41 42), 055 (55 56), 070 (61 70), 071
(64 71), 072 (72 74), 077 (77 79), 112 (112 116), 115 (115 117) and 307cann (84 307). "Army" 4 is a change of
the map's light: Graphics' `SetGamma` (0x4101d0, script 140) calls slot 7 with 4 for VIDs 0 to 2047 in
turn and each of a ring paints all four palettes again from its own `armyGamma` - in the original the
sharer with the highest number won, whatever it had been given (F36); LocoFix paints each army's palette
from the sharer that was given that army's colours last. `SpriteVid_Draw` (0x450f10) draws an object with
the palette of its army (Object+0x28 bits 10-11), or - when the object has a colour shift of its own
(`Object_SetGamma` 0x448a20, ObjectExtra +0x18: the highlight of the player's flagman and of the object
under the cursor, "The state bar" below) - the original palette with that shift and the light, without the
army's colour. A picture drawn with no object behind it - `Graphics_DrawVid` (0x411a00: the health bars, the
loading frame, the editor's previews) - goes the same way: it builds a stand-in object on its stack
(`Object_Construct` with no parent, which gives it the army of the VID's weapon, the VID's default army) and calls
the VID's DrawObject (vtable slot 3, `SpriteVid_Draw` for the software sprites) on it, so the picture shows its
default army's colours; the call takes no palette or army of its own. LocoFix (`army_colours.cpp`
`draw_vid_army`) replaces that call (0x411bbf: `mov ecx,edi` / `mov [esp+0x10c],ebx` / `call [edx+0xc]`, the
store kept, the call ours): with an army asked for, the stand-in carries it in its flags while it is drawn and its
own again afterwards (the constructor counted it in its VID's army and the destructor uncounts it by its flags).
The engine still picks and paints the palette, so the picture is what an object of that army shows on this map -
on a map whose player took another side's colour too -, and a VID with no per-army palettes looks the same in every
army. The editor's Place previews use it (editor-ui.md "The bar's tools and the army placed").
The light is ADDED to an army's shift: the palette is the original through `SpriteVid_ApplyGamma` (slot 12; 32-bit
`SpriteVid32_ApplyGamma`; one colour `Color_ApplyGamma`: per channel c x (256 - darken) / 256 + brighten, the fourth
byte never read) with the shift plus Graphics' gamma (+0xba0/+0xba4, read at the painting) byte by byte with
saturation (`Gamma_AddSaturated` 0x44ebe0, paddusb), except for class 8 and VID flag 0x800, which take no light. A
shift whose fourth byte carries `KIND_COLOUR_MARK` (the editor's colour of a kind) gets the light laid over it
instead (`army_colours.cpp` `under_light`; editor-ground.md "The colour of a kind").

## Trains and rails

What `Engine_*`, `Train_*`, `RailDot_*`, `RailMap_*`, `RailPos_*` and `Depo_*` show (0x404640-0x40c2d0,
0x4325d0-0x4355b0); structs `Engine`, `RailDot`, `RailLink`, `RailPos`, `RailMap`, `TrainStats`,
`Depo` in `re/types.txt`.

**The rail network** (`g_railMap`, "R_MAP" in the log) is a graph of points (`RailDot`, "R_DOT").
Every rail object (B_RAIL) puts two points when its direction is set (`Rail_Action`
ACT_CHANGE_DIRECTION): not at its ends but a quarter of the sprite size from its centre
toward each end (12-direction tables of +-1 at 0x47e908/0x47e938 and 0x47e998/0x47e9c8,
times sizeX/sizeY and 0.25; z + the VID's altitude), links them, and links each one to the
point it finds three quarters out (scale 0.75) - which is the near point of the next rail
only when that rail's end at the joint points the opposite way. So rails join where their
end vectors are opposite: a straight horizontal rail and a straight diagonal that touch are
not linked, the curve shapes join them (mission 1 never puts a horizontal straight next to
a diagonal). Points closer than 2 px with the same z are shared (reference counted; the
coordinates are truncated to whole px, `RailMap_FindDot` takes |dx| and |dy| under 2), and the look-out
finds a point the same way - so a rail laid half a rail along over another merges into it (The Factory's
1739.5,725, MAP_RULES.md 3 "Where rails link"), and rails moved off the lattice link within 2 px. This
is how a branch works: two rails with the same centre (a straight and a curve) share their
first point. A rail whose end lies at another's centre and points along it shares that rail's point
too (its point a quarter out is the other's) and its look-out finds the other's second point: a branch, or
a merge, half a rail along - the maintainer's crossovers between lines one step apart are built so
(editor-objects.md "Dense track"). The shape and the height come from the frame of the direction,
`((direction + dirHalfStep) & 255) * nDir >> 8` (3 and 37 for VID 610; the flat shapes are
frames 0-11, the directions 0, 6, 13 ... 76): frame % 12 picks the end vectors, frame / 12 the
group. The height of the points: z + the VID's altitude + an offset from two tables
picked by the group - zero in the exe (.bss, 0x4a9d84 and 0x4a9d94), and
`Rail_Action` stores sizeZ in the second entry of the first and the third entry of the second
on its first call - so groups 0 and 3 are flat, group 1 raises the point of end 0 and group 2
the point of end 1 by sizeZ, 11 (ramps; l11 and l15 climb with them, e.g. direction 179 is
frame 26: a diagonal rising toward its end 1). The flat rails of the maps put their points at
z + 10: 76 for rails at 66, as the saved engines of the game's maps store them. The look-out
point of a rail end has the height of its own point, and `RailMap_FindDot` wants the same z, so
rails link only where their points are at the same height; the rail ends pointing the same way
at a joint share one point (a junction's point: the far points of its rails and the point
across). `map_tool.py rail_of`, `rail_point_links` and `check-track` model this; on missions
11, 12 and 15 the links logged in the game (the editor's test command `D`) are exactly these.
A rail links only through its own two look-outs, when its direction is set (laid, loaded, put back):
`RailDot_Connect` adds the link both ways, but nothing looks again from the rails already there, so the
look-out of a rail laid earlier never finds a point of one laid later. Ends meeting the opposite way find
each other's point both ways, so there the order does not matter; where only one look-out finds the
other's point - an end in the middle of a curve, two diagonals whose tips are a lattice step apart, a
rail laid half along past another's end - the link is there or not by the rails' order (loading: the
map's order). Found on a tester's map (issue #24, CaptureTheGear 745.5,250: a diagonal ending in the
middle of a curve laid after it, its point 763,237 with one link only, `D`). The editor's marks lay the
rails on a copy of the network in the map's order and ask it (`rail_net.h`, editor-objects.md "The
network's answer"); on the 20 missions that copy and `g_railMap` give the same answer at every rail end.
A point has at most 6 links (a 7th is dropped on the full side only - the other point keeps its half,
"R_DOT: Too many links"); a link stores the other point, its
length (y counts 1.5 times), the index of the way back and its direction. After a level is
loaded `RailMap_FindCrossings` marks links that cross another track (a grid of 75 px cells),
because a moving train there blocks the other track. Per point: `broken` (a destroyed rail
here), `semaphore` (script `SetSemaphore`; the value 4+army on both ends of a link closes it
for that army - the AI scripts use it to hold trains), `pushLink`/`pushFlag` (script
`SetPushLine`: a one-way line - no train may enter it against its direction; with
push_flag the train on it is pushed: factory exits) and `occupant` (the car standing there).
The rail debug view (World flag 0x2000) draws all of it.
A push line (`SetPushLine`, 0x4346b0) floods from its end's point (`RailDot_Flood`) and walks back
from its begin's, each step to the neighbour one flood step nearer. The flood is the route search's
too and answers "found" also at a car standing on the rails, so when the two points are not joined
by rails and a car stands on the end's part, the walk starts from a point the flood never reached,
finds no nearer neighbour and never ends: the level hung after its first frame. LocoFix
(`push_line_guard.cpp`) looks for a way along the links first and leaves such a line out with one
log line; the editor's Check the track names it (changes.md 276).

**A train** is a chain of `Engine` objects (B_ENGINE - locomotives, wagons, the repair car
VID 85, the arsenal VID 45, the brander VID 97 ...) through `prevCar`/`nextCar`; the first car
(no prevCar) drives it, the others only follow (`Train_Update` returns at once for them). A
car has two rail positions, `front` and `rear` (`RailPos`: the point left, the link, the
distance along it), `Weapon.length` (48 px) apart; it is drawn halfway between them and turned
along them (`Engine_UpdatePosition`). A locomotive is a car whose `Weapon.power` exceeds its
`Weapon.mass` by more than 1. `TrainStats_Compute` sums a train: power, mass, the speed of the
slowest locomotive reduced by the load (PROP_SPEED), hp, firepower, ammo - `TrainProperty`
returns these, `Engine_Move` sends the script events TrainNotAmmo (ammo below 11 %) and
TrainDamage (below half hp) once a second.

**Commands** (`Engine_SetTrainCommand`, set on every car): COM_ENGINE_MOVE (23) to a point
(`goalDot`; ACT_MOVE takes the nearest point), COM_ENGINE_MINE (24) - to a point where the
repair car lays a mine (VID 86, after `Options.mineLayTime`), COM_ENGINE_PATROL (25) between
`patrolFrom` and `patrolTo` (swapped at each end), COM_ENGINE_LINK (26) - couple to the goal's
train, COM_ENGINE_CLASH (27) - ram it, COM_ENGINE_ATTACK/ONEATTACK (28/29) - drive to shooting
distance of the goal (the shortest range of the train's turrets) while the turrets get
COM_ATTACK/COM_ONEATTACK. ACT_ATTACK, ACT_LINK_ENGINE (150), ACT_CLASH_ENGINE (151),
ACT_FORCELINK_ENGINE (152) of an engine map to these.

**A shot at a point** (ACT_COOR_ATTACK, 37 = act 0x25, var1 x, var2 y; the player's forced attack, Shift and the
second button on the ground: `Player_HandleMouse` 0x4315cf gives it to the flagman with the cursor's map point). x, y
is a point of the screen's plane (a ground point at height z is drawn at y - z). `Engine_Action` (case at 0x4074da):
the repair car (VID 85) takes COM_ENGINE_MINE and the brander (97) COM_ENGINE_CLASH at `RailMap_FindNearestDot(x, y)`;
any other car makes a marker object of the empty VID at x, y + h, h + 19 (h the ground's height, 0x475394 = 19.0 the
marker's lift; the code adds ftol(h + 19) - 0x13 to y) and gives the train COM_ENGINE_ONEATTACK (29) at it. A car
without power so ordered becomes the train's attack car, and only its gun gets the gun's COM_ONEATTACK (4); the
flagman's order goes to every gun. The train drives (route to shooting distance) when no gun reaches the marker. Each
gun fires once and drops the command; the train's goes back to 0 (measured in the test rig, changes.md 447: a mortar
train 300 px from the point - two shells, ammo 40 to 38; 1100 px away - drove some 60 s round the loop, one shell).
`Object_Action` (case at 0x447855) does the same for a gun or a unit given the act itself: the marker as above (a VID
whose kind word is 8 takes the height at y + 80 and 80 above it) and the unit's own COM_ONEATTACK; a gun so ordered
out of its range drops the command within 2 s and nothing moves. A gun busy with an enemy (COM_ATTACK) fires at
the point when ordered and takes the enemy up again. `FindNearestSprite` (script 72) finds a car by its map x, y but
not a linked gun; a script takes the gun with ACT_GET_LINK. h was read at x, y -
north of the ground drawn there on raised ground; LocoFix reads the ground shown at the point (`point_attack.cpp`,
`ground.h` shown_at, the editor cursor's rule; F75, changes.md 448). `Object_Attack` (ACT_ATTACK on an object) checks
`Object_CanAttack` (0x44b360, the weapon's mask against the target's sprite type) except for a marker of the empty
VID; a decoration (U_Terrain) is never attacked so - the train keeps COM_ENGINE_ATTACK at it and no gun takes it (a
snowdrift 283, measured 50 s) - and ACT_COOR_ATTACK at its point is the way.

**Driving** (`Train_Update`, every frame for the first car): the train accelerates toward
`targetSpeed` (`Engine_Accelerate`; `Train_StartRoute` sets it to the stats speed, its sign is
the direction), the front advances along its link (distance + a 16-bit fraction), and at each
point `RailPos_FindRoute` chooses the next link by a route search: `RailMap_BeginSearch`
resets the costs, `RailDot_Search` goes depth first over the links, keeping the best cost per
point and incoming link. A link is allowed by `RailDot_CanPass` (semaphore of the army,
another train standing on the next point unless it has the same goal, push line); a turn
of 0x20 or more from the link it came on (`Math_DirectionOfVector` of the points' dx, dy; rails linked end
to end turn at most ~35 degrees, 25 of 256, at a point - only a V, two rails sharing a point, makes a
train turn round between them) means reversing, which needs room for the whole train behind a switch
(`RailDot_HasRoomToReverse`) and costs the train length. The route ends at the goal point,
at a car of the goal train or at shooting distance; when the goal cannot be reached the point
nearest to it is used. The route is kept in `Engine.path` (the player's train shows it with
VID 603 markers, `Train_ShowRoute`). A negative result reverses the train (`Train_Reverse`
swaps the chain and the ends of every car). Arriving stops the train (`Train_Stop`) and sends
TrainArrive; a broken point limits the speed to `Options.brokenRailSpeed` (smoke VID 588) and
the rails around it are repaired when the train passes (`Rail_RepairAt`) - only the repair car
keeps its speed. Then `Train_HandleContact`: touching another train couples them
(`Engine_CanCoupleWith`: one links to the other, or a pushed train of the same army) - an
enemy car coupled to a locomotive changes sides (EnemyLinked) - or collides (`Train_Collide`:
the speeds are averaged by mass; ramming above `Options.crashSpeed` damages the hit cars,
halving along the train; TrainClash). Finally `Train_MoveCars` moves every car behind the
previous one and runs over objects with VID flag 0x4000 (5 damage).

**How the cars follow** (`BUGS.md` F24, `train_fold.cpp`). The cars keep no path of their own. A
car's two ends are `RailPos`es: the front end counts from the point behind it along the link ahead
(`front.dot` is the point the front left), the rear end from the point on the car's front side along
a link toward the back - so `Train_Reverse` only swaps the two. Each frame `Train_MoveCars` puts every
following car's front end exactly on the rear end of the car in front (the same place, the link the
other way round) and `Engine_UpdateRear` (0x40a310) lays its rear end `Weapon.length` (48 px) behind,
from `front.dot`, the link back from it and the old `rear.dot`; `Engine_UpdatePosition` draws the
car halfway between the two ends and turns it from the rear end to the front. Its branches: the front
over 48 px along its link - the rear on the same link (`rear.dot` the link's far point,
`rear.distance` = link length - front distance + 48, more than the link when the rear is past the
end of the track: it goes on along the link's line); `rear.dot` is `front.dot` - 48 - front distance
along `rear.link`; the front did not cross a point - the link from `front.dot` to `rear.dot` (none:
`ENGINE n: 0 rail 1` and the link nearest the way back), on it when it is long enough, else 48 - its
length - front distance beyond `rear.dot` along `rear.link`; the front crossed a point - the same
from the point it left (`zmdots5` / `zmdots6`, which short curve pieces give in normal play too).
This holds while every `rear.link` leads away from the car and there is track behind every rear end.
Two cases broke it. A car with a car in front whose `front.dot` is a dead end (a point of one link: a
buffer stop, the end of a factory's spur) - a car coupled behind a car hanging past a buffer stop -
had its rear laid forward along the one link: turned round, its rear end under the car in front (a
wagon 12 px past a buffer stop, coupled behind a train, came out 12 px from the car in front). And a
`rear.link` leading from `rear.dot` back to `front.dot` while the rear belongs beyond `rear.dot` made
"beyond" go back onto the car: at a dead end the one link is that way, and `Engine_PutOnRails` (each
end on the link nearest to it, from the nearer point) leaves `rear.link` so for cars made on open
track too - a factory standing on its spur's dead end (ten of the campaign's: l06, l08, l09 two, l10,
l12, l15, l16, l18, l20) released every car 34 px long and drawn 12 px forward, and two carts made by
a script `Create` 48 px apart on a main line came out 12 px apart, the second on the first. The
engine noticed only the jump when such a car moved again and its rear was laid anew: a car more
than 30 px from where it was in x logs `zm-error` (the authors' "the cars collapse") in `error.log`.
`train_fold.cpp` runs `Engine_UpdateRear` and corrects only a result that is folded (the rear end
nearer the car in front than the front end, or the ends under 40 px apart with the front end farther
from the dead end or turning point than the rear end), in those two cases only: the rear end past the
dead end on the line of its link, or beyond `rear.dot` on the link that goes on from it the
straightest. A car alone or first in its train with its front at a dead end is left as the original
lays it: the missions save single cars against a buffer stop with both ends laid on its link, drawn
where they were placed (l06, l12, l15; a car made by script right on a buffer stop collapses the same
way), and l12 a neutral train facing a buffer stop with its front end at it. Reproduced and checked on
a test copy of POLIGON (`notes` of the train-fold session: three straight spurs with a buffer stop
each, cars made by script at set distances from it, the factory moved onto its spur's dead end, cars
made on the main line). Such a single car at a dead end is folded the other way round too (`BUGS.md` F38): both ends are counted from the dead-end point along its one link, the front d from it and the rear 48 - d, so it is drawn whole with one end at the dead end while its front faces the track, and `Train_Reverse`, which turns a car round by swapping its two ends, leaves it facing the track. A train coupling to it from the track touches it front to front and `Train_HandleContact` turns it round to make it the joined train's first car: it faced into its own train, the cars behind were laid on top of it, and the train sent off drove through itself (the locomotive came out at the dead end beyond its wagons); a train pushing it drove it into the pusher. `train_fold.cpp` lays such a car facing the dead end when `Train_Reverse` makes it a train's first car - the front at the dead end, the rear 48 behind, where it was drawn - and turns a first car with cars behind it that is still so in `Engine_UpdateRear` (a coupling front to rear does not turn the touched car); a car alone that nobody touches stays as it was laid. What it does not touch: `Depo_ReleaseUnit` deletes whatever stands on the
factory's place before it makes the next car (`AskPlace`), a car of its queue still at the door too (the
train loses it); a train pushed out of a factory moves until its last car has left the push line and
pushes whatever stands in its way (a train of another army, a braking locomotive), so the queue does
not back up to the door in play; a pushed train stopped by a red light of its own army reverses there
(`Train_Update`), and the next pushed cars can then roll onto it from behind; a script `Create` on an
occupied point puts the car on the nearest free place (the authors' `StartCreateTrain` lays a train car
by car that way); `Train_HandleContact` couples the moving train's first car behind the touched car
(reversing the touched train for the contacts front-to-front and rear-to-rear, or when it has a car
behind).

A car longer than two links (`BUGS.md` F88: a mod's car of 81 or 94 px; the links are 35-51 px) can be
put on the rails with its `rear.dot` no neighbour of `front.dot`: a map's saved ends, `Engine_PutOnRails`
(each end on the point nearest to it) and so a script's `CreateSprite`, a factory and an arrival. The
branch for a front that did not cross a point then logs `ENGINE n: 0 rail 1`, takes the point next to
`front.dot` the straightest way back as `rear.dot` and keeps `rear.link` - an index into the old point's
links. Outside the new point's list (an edited map's junction with its link back at index 2, the new
point of two links) `Train_MoveCars` lays the next car's front from it before `Engine_UpdatePosition`
notices it (`link>nolink`, which sets the last link): that front's link leads to no point and
`Engine_UpdatePosition` reads it at 0x408c45 (C0000005, the level's first frame). Inside the list it is
a link picked by chance. The game's own cars meet `rail 1` too (l13 every run: the carts and
locomotives a script makes on taken places) but never with a link outside the list (no `link>nolink`
in any of the rig's archived logs). `train_fold.cpp` puts `rear.link` right after such a call: outside
the list for every car, inside it only for a car longer than 63 px (the game's longest rail object, the
stone on rails); the link toward the old point when it is the new one's neighbour, else the one that
goes on the straightest, else past a dead end on the line of the link to it.

The engine's rule keeps `rear.dot` at most one point from `front.dot` and puts the rest of the car on that
point's link: for a car longer than two links `rear.distance` goes past the link's end (95-105 on links of
35-36 for cars of 80-106 px) and the rear end on along the link's line - off the rails in a curve, and a
link out of its place where the next car's front is laid from it (`Train_MoveCars` gives that front a
negative distance, and the car behind, of any length, a rear past its link in turn). Turned round
(`Train_Reverse` swaps the ends), such a rear is the first car's front, past its link; at the next step
`RailPos_FindRoute` (0x4334f0) takes one link off it and cuts the rest to the next link's length (its last
lines), and the train jumps back the way it came by what was cut (33 px on the try-out map's south bridge;
`BUGS.md` F90). So a car longer than 63 px has its rear end laid by `train_fold.cpp` with `long_car.h`
instead of `Engine_UpdateRear`: from the front back along the rails point by point until the car's length
is used up, `rear.distance` under its link's length but past a dead end (on the line of the last link, the
engine's rule there); at a junction the way that reaches the car's old `rear.dot` (the way it came by, at
that point its old `rear.link`), when that point is not found the straightest (`RailDot_LinkTowards`).
`rear.dot` is then no neighbour of `front.dot` for such a car, which only `Engine_UpdateRear` assumed;
`Engine_OccupyDots` marks the two end points as for any car (the points between are not marked, as the
points under a long car were not before). Cars of 63 px and less are laid by the engine as before.

**Repair car and arsenal**: once a second the repair car (VID 85) heals the most damaged car
of its train by `Options.repairAmount` and rebuilds destroyed turrets; the arsenal (VID 45)
gives `Options.arsenalAmmo` to the car missing the most ammo. The engine knows the two by these numbers
only; a mod's car with a `carRole` counts as one of them (`car_roles.cpp`, mods.md "A car's role"). The repair point (building
VID 104, `Building_UpdateWorkshop`) repairs cars of its army that stop next to it - only
the car nearest to it, within 50 px (checked in the sandbox: a locomotive standing in the
repair point went from 45 to 150 hp at once, the gun wagon behind it stayed at 22 hp; with the
repair point's one-way push line (push_flag 1, as the missions have it) the train is pushed through
and the wagon came to 75 - full, the player's army has 1.5x hp - as it passed), and takes over
enemy wagons brought by a locomotive of another army.

**The repair point a train goes to** (`repair_choice.cpp`, BUGS.md F57). The key R of the flagman's train
(`Player_HandleHotkey` 0x430c70) calls `Train_GoToNearestRepair` (0x4088e0), which in the original takes the repair
point nearest to the train in a straight line (`FindNearestSprite` 0x420840 - the longer side plus half the shorter,
15000 px) among VID 104 of army 0 and army 2 alike (mask 0x50868), and only when there is none a ruin of one (VID 105,
0x50869), then `Engine_MoveToPoint` to it. A neutral point repairs nobody (`Building_UpdateWorkshop` repairs its own
army's cars only), so a train sent there stood, unless the map's script captures the point as it comes
(`LMasterCapture` of missions 2, 3, 6, 8, 16; `CaptureTact` of editor maps); and the nearest in a straight line could
be across the map by the rails (the rig: POLIGON's train on the top line was sent to a neutral point under it in a
straight line and drove round the map). The enemy's AI (`TrainsTact`) sent every damaged train to one point, the last
army-1 repair point of the unit list, chosen once in its `iff(1)` at the level's start - a train beside another
point of its own drove to that one (the maintainer's map "Road to home", 2026-12-10), and a destroyed point stayed
the goal while another stood. LocoFix now hooks 0x4088e0 always and picks by classes, in order: the train's own
army's repair points, then the neutral ones (army 2), then the ruins of both; the first class with any gives the
point. The train's army is its locomotive's (`Engine_FindLocomotive` 0x407fa0, the first car that pulls), the first
car's only without one: a train towing another army's cars in front of its locomotive would otherwise go to the
other side's point, which neither repairs it nor takes the towed cars over (changes.md 318). Within it the nearest by the route the train would drive: `RailPos_GetRouteLength` (0x4352e0) from the first
car's front to the rail point nearest to the building (`RailMap_FindNearestDot3D`, as `Engine_MoveToPoint` takes
it), with `COM_ENGINE_MOVE` - the engine's own search of `Train_StartRoute`, so one-way lines, dead ends, the room to
reverse and the links other moving trains cross count as they do when the train sets off. The search writes the
train's route (`Engine.path`, `pathLength`), which is put back after each point; its globals and the points' costs
are set again by every search (`RailMap_BeginSearch`). A point the search does not reach (cost 0xffff) is no
candidate while another of its class is reached; when none is, the class's nearest in a straight line, as before.
A class of one point takes it without any search, so a map with at most one repair point of each class - all 20
missions - plays as before, step for step. The points are walked as `FindNearestSprite` walks them (layers 0-12,
each list from its end), ties to the first: the world's state alone, the same on both machines of a match, where the
key is a command of the train's army (`mp.cpp` `C_REPAIR`, run at the turn's step). The enemy's AI asks for its own
army's points only: `RepairPointFor(unit)` (188, `game/maps/script/trainstact.lgc.patch`), called when a train
starts needing a repair and again at each of its 3 s retries, and the train's own goal (`ai_repair_x`, `ai_repair_y`)
ends the repair within 50 px; with no point of its army the old point stays (there is none: the gate
`GetVid(104, VID_COUNT1)` sends such a train to `ATA_CLASH`). The AI captures nothing, so a neutral point would only
hold it. The original sent every train that needed it at once (health under 70 %, ammunition under 10 %): trains with
the same goal do not see each other in the route search (`RailDot_CanPass`), so two of them met nose to nose and stood
for good (missions 11 and 17 in the rig, 2026-12-22), and a moving train couples to a train of its army that the
point's push line pushes (`Train_HandleContact`; mission 17: two trains became one of 6 cars at the point). Its move
was given again only when the train had no command, so a train stuck with one never tried again. Now one train at a
time goes to a point (`RepairFree`, changes.md 469): a train that needs a repair keeps its task while the point is
busy and asks again at its next turn. The point is busy while a train of its army that can move (PROP_SPEED) is on
its way to it - it has moved 20 px within 30 s and come nearer to the point within 120 s (a route may lead away from
the point first: mission 11's does for some 40 s) - and after that train's trip, until it is 250 px from the point or
40 s have passed; a train that stops within that after its trip is sent off once (`MoveAway`, as the AI sends a new
train off its factory). A trip that is stuck so does not hold the point, and its move is given again every 30 s
(`RepairProgress`; the log says `AI: the train ... on its way to repairs is stuck`). The point counts as just left
from the moment a trip ends (`RepairEnd`), not from the train's next turn. With many damaged at once the
last waits its turn: in mission 17 with nine hit at once one trip ended every 30-90 s, none stuck. The trains still
couple on a push line (mission 14: 10 cars, mission 11: 16 in one run of two); 550 splits them again (below, "The
enemy's trains coupling with each other"). LocoFix.log says each pick (`repair:` lines, with each searched point's cost and the searches' time); a
class of two points cost 0.1 ms on POLIGON and 0.4-0.8 ms on a 2048 x 2048 map with some 30 trains (the rig,
2026-12-10), once per key press or per AI train starting a repair (and its 3 s retries while it stands).
When the player has no repair point of their own, R says so on the message lines of the train's army's player, as
the scripts' `MessageText` (script 114, 0x4325b0 with a `String*` and the place as floats): `[Editor]
PlayRepairCapture` going to a neutral one (its place is the line's click), `PlayRepairNone` with none to go to or
only a ruin. Not in a match: a message's line is an object of the world, made there for one machine's player only.

**The enemy's trains coupling with each other** (changes.md 550; the maintainer, 2026-12-22: the computer's trains
may couple, but it must see when a train has become too long and uncouple it by the make-up it had). Two trains of one
army couple without an order in three places only:
- the engine, `Engine_CanCoupleWith` (0x40ab30) at the contact (`Train_HandleContact` 0x40abb0): besides a link
  order aimed at the other train, two trains of one army couple when either is `pushed` - it stands or rolls on a
  push line with push_flag 1 (a factory's exit, a repair point's line, a level's entry; `Train_Update` sets the flag
  each frame, 0x40b6e5). Nothing else is asked: no speed, no direction, no command. Anywhere else they collide
  (`Train_Collide`, the script event TrainClash). The same rule makes a factory's cars into a train (each new car is
  pushed into the ones before it) and lets a train arriving over an entry's push line join one standing there;
- the authors' `TrainClash` (`ai_events.lgc`): two army-1 trains that collide are coupled at once
  (`act_forcelinkengine` both ways) when either has no locomotive or either is not in the AI's list (`ai_trains`);
- the authors' `dTrainSplit` (`ai_default_event_inherit.lgc`): the two parts of a train of one army are coupled again
  when the engine splits it - only when a car in its middle is destroyed (`Engine_Destruct`, the event TrainSplit);
  `BreakTrain` raises no event. Mission 2 couples all its AI trains to each other once its objects 21 or 26 are gone.
The AI's own orders to couple to its army's trains (`ATA_LINK`: a lone locomotive, "Single Steam"; a miner with no
mines left, `ConnectExistsTrain`; the rebuild part, changes.md 470) all fail in the original: the `ATA_LINK` step
couples only to a train with another army's car in it (`!CheckEnemyInTrain`) and otherwise sends the train to ram.

What the original then did: when two of its trains are in one chain, `TrainsTact` lets one slot go ("U_Trains:
Annulating One" - its train, task and type are cleared), so the long train drives on under the other slot's orders
and the start train of the slot let go is built again where the mission renews it (`start_trains_renew`: missions 11,
14 and 17 renew some of theirs). The authors' own split, which cut such a train by its number of cars and at its
locomotives wherever it stood, is commented out. In the rig (the probes of changes.md 469, which damage several trains
at once) every long train came from a coupling on a push line followed by that letting go, and none came apart again:
mission 14 - a train just repaired, pushed along the point's line, and the patrol train crossing it, 7 cars and then
10 with a third (to the end of the run); mission 11 - 6 cars, and 16 with five locomotives in one run (its stand
trains stand about its point); mission 17 - 6 cars; foundry 9; Guarded Highground 10.

Now (550, `trainstact.lgc.patch`, `CoupledTact` before each AI train's turn): each AI train's make-up is remembered
while it runs alone - its first and its last car and how many (`ai_mk_a`, `ai_mk_b`, `ai_mk_n`, script globals; at a
RESTART the level's script starts again and so does the memory). Two trains of the AI in one chain are no longer let
go: the one whose make-up stands at an end of the chain is split off there with `BreakTrain`, at once when no car of
the chain is on a push line (`TrainPushed`, script function 73, LocoFix `train_pushed.cpp` - on one the engine would
couple them again at their next touch) and when each part keeps a locomotive. `BreakTrain` uncouples the car from its
neighbour nearer to the place it is given, compared with the cars' own x, y: the script passes the place of the car
across the cut (the original's own call added the ground's height to y, which picks the wrong joint on a slope -
mission 11, one wagon off, before it was fixed). The part split off stands 10 s (`COUPLED_HOLD`) while the other
drives on, then starts its task again; until the split the chain follows the orders of its lowest slot only. A chain
of three is split one end at a time. A make-up that no longer fits (a car destroyed, a train the AI did not know as
one) or a split not possible in 90 s (`COUPLED_WAIT`): the original's letting go. The log says each step (`AI: a
train coupled on touch ...`, `AI: a train of N cars split at ...`, `AI: ... could not be split ...`, and a split that
did not give back the remembered cars). Left as they were: a factory's train, lone wagons coupled by TrainClash (no
locomotive), the AI's link orders and 470's rescue, the player's trains (only the AI's slots are read), a match: there
is no AI army in one and `TrainsTact` - the only caller of `CoupledTact` and `TrainPushed` - never runs (the match maps
PERMAFROST and CLIFFWOOD do not call it; SANDBOX's tact returns under `#ifdef PVP` before its call,
`maps\custom_maps\SANDBOX\SANDBOX.lgc`; lockstep-design.md "No AI for army 1"), so a match only compiles the patched script. Not done (a later step): giving way at a switch
or a push line, a train waiting off the main line, and a limit by the length of the place a train has to use (the
script cannot read a push line's or a siding's length).

**Wagons left without a locomotive** (changes.md 470, a design for the maintainer, 2026-12-22; nothing built). Today:
- army 1 under the AI (`trainstact.lgc`, campaign and editor maps alike): `UnitDestroy` moves the train's slot to its
  next car, so the wagons keep the slot and its task. Where the authors' rebuild is on (missions 5, 8 and 9 and the
  editor's maps; missions 3 and 10-20 have `NOT_REBUILD`, missions 1, 2, 4, 6 and 7 no factory of army 1) the slot is
  marked to be rebuilt (task2 `ATA_REBUILD`) and the factory builds the lost cars and a locomotive
  (`BuildRebuldTrain`, a "part", type `ATT_REBUILD_PART`, one part in the whole AI at a time, `BuildLinker`). The
  part never couples: its `ATA_LINK` step couples only to a train with another army's car (`!CheckEnemyInTrain`)
  and else rams (`ATA_CLASH`), and a new part is built every ~40 s (mission 5 in the rig: 7 lone locomotives at its
  factory by t=420). The wagons' own turn to the rebuild (`DepoFree`, `ai_change_task(i, ATA_REBUILD,
  O_TO_TASK2)`) does nothing - `O_TO_TASK2` returns when task2 is set, and it is. Everywhere the wagons stand for good
  and their slot keeps its task, so the start train's renew (`start_trains_renew`, which builds a lost train again
  only when no slot has its task) never comes: a lost train is not built again while its wagons stand. In the rig
  (a trial of the fix below, mission 5) both rescues coupled at t~75 and ~150 and the trains went back on patrol.
- other armies have no AI; the editor's "rebuilt when lost" (`PlanWatch`) builds the whole train again when the
  locomotive is lost, and the wagons stand. For army 1 both run: the AI's part and the runner's replacement, one after
  the other in the one factory (Guarded Highground: the replacement 186 s late).
- a match: every AI event returns under `PVP` (army 1 is a player); nothing of this runs.
- the missions' own scripts: none places a wagon meant to be captured or counts the enemy's trains by their cars; 13,
  17, 18 and 20 read the AI's slots for their kamikaze and fight rules, 2 couples its AI trains, 19 makes a start train.

The rule (one train per lost slot; what the original evidently meant - the part exists for this):
1. A lost locomotive: the wagons keep their slot and wait (as now) when they are army 1's and have 40 % health or
   more (the original's own line for giving a train up to ramming); else the slot is freed at once.
2. The factory's part is the rebuild: it holds the lost cars and a locomotive, drives to the wagons and couples (the
   `ATA_LINK` test lets a part through to its army's wagons); the slot then has its train again, whole, and goes on
   with its task; the part's slot is freed (the original does this when it has coupled).
3. Called off - the wagons are taken (EnemyLinked already empties their slot), destroyed, under 40 %, or not reached
   in 300 s: the part goes for other wagons of its army that wait and that no part is on its way to, and becomes their
   rebuild; else it takes the lost train's slot and task itself and is the lost train from then on: it lacks the cars
   the wagons had, so the original's own completion runs - a slot with cars missing is marked `ATA_REBUILD`, its
   train drives to the factory (`ATA_REBUILD` with no part yet: `ACT_MOVE` to the factory), the factory builds only
   the missing cars without a locomotive (`BuildRebuldTrain` adds one only when the train cannot move) and the train
   couples them by an order (`ACT_LINK_ENGINE`, which the engine allows). This needs the `O_TO_TASK2` call fixed.
   No reserve: the AI knows no place to hold a train that is safe - by a factory or a repair point a standing train
   is coupled by the next one pushed along the line (above). Ramming stays the last end only where the part has no
   slot to take (its lost train's slot was taken back meanwhile).
4. The slot freed (1 or 3): the start train's renew builds it again at its own pace (RENEW_TIMEOUT), and the AI's
   limits hold - the renew counts slots by task. The editor's `PlanWatch` must wait for the same: for a train of army
   1 under the AI it builds again only when the AI has freed the slot (or never, when the part took it).
Counting at each moment: one lost slot has its wagons and at most one part (two slots, one train's cars, as the
original); a part that couples frees its own slot; a part that takes the slot is that slot's train; nothing is built
for a slot that has a train or a part. Balance: in missions 5, 8 and 9 a lost train comes back sooner, with its old
wagons; in missions 3 and 10-20 the rescue stays off (`NOT_REBUILD`), but step 1 and 4 change them - a train whose
locomotive is lost is built again by its renew (missions 3, 10-12, 14-18 have renewing start trains), where today its
standing wagons stop that; the maintainer decides whether that is meant (the authors' renew) or the rescue's rule
should leave `NOT_REBUILD` missions as they are. Saves: the new state is in script globals beside the AI's own;
whether a saved game keeps the script's globals was not checked. Cost: the script some 150 lines (a trial is in the
proof folder), the runner's `PlanWatch` some 30, then the rig: the cases of changes.md 470 (worth / not worth / cut
off / part destroyed / taken by the player before and during / whole train lost) on an editor map and missions 5, 8,
9, and the 20 missions' logs before and after for trains built, coupled and lost - one to two days.

**Fire on damaged cars**: at half hp `Object_SetHp` (0x44a840) starts ANI_WOUND, whose child is
for every car and gun the fire generator VID 300 - a Linker (B_LINKER, `Linker.parent` +0x80) that
`World_CreateObject` appends to the object's link chain and whose STAND throws the flames VID 730
(no frames of its own, `vid\empty.vid`). A gun wagon's gun burns on its own: `Engine_Action` passes
the damage to the gun while it is there (the health bar shows the gun's hp, `Object_GetHp255`), so a
wagon can have two fires, its own and the gun's. When the hp rises above half again - a repair
point's or the repair car's repair, any heal - `Object_SetHp` deletes the first object of that VID in
the link chain (`Object_DeleteLinkedOfVid`), one only. `Object_SetArmy` (a capture, ACT_SET_ARMY)
changes the army first and then sets the hp scaled to the new army's maximum, so `Object_SetHp`
compares the old hp, still of the old army's scale, with the new army's half: a car taken from the
player's army (1.5x hp) to another at 34-50 % of its hp starts ANI_WOUND a second time and gets a
second fire, and a repair later deletes one of the two - the car stood at the repair point whole
and burning (the maintainer's report of 2026-12-06, an enemy repair point that took over the
player's wagons; reproduced in the test rig, `BUGS.md` F45). LocoFix `repair_fire.cpp` hooks
`Object_SetHp`: after a rise above half it deletes every fire generator of the object's own (the
Linkers of its ANI_WOUND child VID whose parent it is) that is still linked.

**A missile's steering and target** (LocoFix `cannon_goal.cpp`, `BUGS.md` F65, F66). Shells, missiles and explosions
are class Cannon (B_CANNON, vtable 0x4752bc). A gun's FIGHT animation makes them (`Object_SpawnChildren` 0x44a1a0):
with a self-directing weapon (P_SelfDirecting) the shot attacks the gun's goal itself (`Object_Attack`), otherwise it
is sent at a point near it (`Object_AttackPoint`: an empty object there, its goal). `Cannon_Move` (0x4024d0) steers
one with P_SelfMoving toward its goal - the missiles 318 (rocket car), 343 (missile tower) and the big missile's
second phase 341 (launched by the first, 340, from VID 62/63, which hands it the gun's goal, the car itself) - with
`Object_RotateTowards` (0x449c70), and explodes it (ANI_DEATH) on reaching it (within 10 px, 20 px in height). A
missile that passes over its goal too high turns back toward it; with its goal close (10-30 px) and more than 0x46
to turn it is not steered for a while (`+0x70` bit 0, until its vertical speed is spent or it is above the goal). A shell with no goal flies on unsteered, and any Cannon but a falling
one (P_Gravity) ends 220 px left or right of the map or 200 px above or below it (an aircraft 120 and 100 px).
`Object_RotateTowards` is every object's turning: `ftol(step * rate + 0.5)` direction units (256 a full turn) a step,
the rate 256 / the VID's rotation time (+0x3c), each step rounded on its own, and the step is the real time since the
previous frame (`Game_Step`, whole ms, at most 71). Short steps round to 0: the big missile (5000 ms, 0.0512 a ms) does
not turn with steps of 9 ms or less, the objects of 2500 ms (most of the game's) with steps of 4 ms or less, and steps
just above that turn by 1, faster than the rate (at the default 60 fps the 2500 ms objects turn 18 % faster than their
data says). LocoFix carries the fraction over for the steered missiles only. A goal deleted in flight is replaced by
`Cannon_OnObjectDeleted` (0x402f10) with an empty object at its last place; LocoFix does the same when a command
takes the goal - the big missile (P_Map) is a unit of the object map, so `Object_CancelAttacksOn` (0x40b050) reaches
it when its target changes sides.
**Factories** (B_DEPO) build cars from a queue of up to 10 VIDs (`Depo_AddToQueue`...
`Depo_ReleaseUnit`); the price is the build time in seconds (a mod may give another: mods.md "In a factory"), taken from `Player.money`. A built
car appears at the factory (objects in the way are deleted), gets the factory's train number and
flag 0x1; the cars of one queue form a train that is pushed out along the factory's push line.
When it leaves the line the cars lose flag 0x1, the locomotives are registered with the player
and the last car of the queue sends TrainCreated. Every VID a factory queues (`Depo_AddToQueue`,
called only by `Depo_Action` for ACT_BUILD_UNIT: the player's panel calls it at once from
`Player_HandlePanelAction`, a script's `AddCommand` / `Action` through the factory's commands),
refuses, replaces (`Depo_ReplaceInQueue`, the panel) and releases (`Depo_ReleaseUnit`) is written
to `LocoFix.log` by `factory_log.cpp` (changes.md 62), e.g. `factory: army 1 at 643,1100 queued VID
35 (queue 1/10) at 10 s - a command`.

**The balloon** (B_BALLOON, `Balloon_*` 0x401000-0x401920, struct `Balloon`) is the airship an
airship cart carries - the cart is an `Engine` (VID 35) whose `vid->link` is the balloon's VID.
`Balloon_AdjustAltitude` (vtable slot 9) is its flight: it hovers at `vid->altitude` above the
ground (`World_GetGroundZForVid`), reserves the cart it is heading for (`Engine.balloonAboard`) and
in its state 2 descends onto it until it can dock (`Balloon_AttachCart` 0x401180, which takes the
cart's behave over and calls `Object_SetLink`). Carried (`uplink`), `Balloon_UpdateAttached` (slot
10) refills its ammo by `Options.balloonAmmo` once a second and turns it with the cart, and once the
cart comes within `weapon.battleRange` of the goal it lets go and attacks (command 3 of
`Balloon_SetCommand` 0x4018b0). Free, it attacks what comes within `detectRange` of it and, with
less than 64 rounds left (or no goal), it looks for the nearest free cart of its army
(`Balloon_FindCart` 0x401060: the same `vid->link`, the same army, no link of its own) to be carried
again.

## Player and the state bar

What `Player_*`, `PlayerBase_*`, `StateBar_*` and `MessageList_*` show (0x424840-0x4325b0, the
message list at 0x424840-0x4252b0); structs `PlayerBase`, `Player`, `MessageList` and `MessageItem`
in `re/types.txt`.

**One Player per army** (`World.players`, vtable 0x4758c4). `World_Construct` creates four with the
types 1, 0, 2, 0; only type 1 is the human player whose input is read (`Player_HandleInput`,
vtable slot 6). The base class `PlayerBase` (vtable 0x475894, ctor 0x42d9b0) holds the army's state:
`money` (1000 on a new level, script `SetMoney`/`GetMoney`), `type`, `army` (0 = the human), the
`flagman` and the object under the cursor. `Player` adds the state bar, the message list and the ten
bar slots.

**The flagman** is the unit under control: `Player_SetFlagman` (vtable slot 5, script
`SetFlagman(army,unit)`/`Flagman(army)`) makes an object the flagman, holds a reference and switches
the panel to the train or to the factory build list. `Player_CanSelect` lets only a train car (class
0x15 = B_ENGINE) or the factory (VID 102) become the flagman, and - with the debug key `E`
("CanSelectEnemy" on screen) - objects of other armies. The flagman is saved in the PLAY record
(`Player_Save`/`Player_Load`). The object under the cursor is `Player+0x24`
(`World_GetSelectedUnit`, picked every frame by `Player_HandleInput`), its name for the tooltip
comes from `Player_GetUnitName` (section `[Units]` of `strings.ini`; the same for every army). With a
train as the flagman, `Player_HandleMouse` picks the cursor (`Cursor_SetCursor`, the types of
`g_cursorNames`) and the right click's order by that object and its army: an object of the enemy (army 1)
or a neutral train, of spriteType above 2, gets the attack cursor (5, far 6, out of reach 12, no ammo 1, an
unarmed train's clash 3) and is attacked (ACT 0x20 / 0x97); a repair point not of the enemy repairs (4); a
building or factory of the neutrals, or a fort or mine (VID 162, 165) of any army with no cannon or rocket
tower within 150 px, gets the capture cursor (15, the click a move there; `Object_HasTowerNearby`); the rest
of the map is a move (2). The enemy's hidden objects (its mines) are never under the cursor. On an editor
map LocoFix takes the pirates as the enemy in these tests (editor-mission.md "The pirates for the player").
The cursor itself is a sprite, `g_cursor` (class `Cursor`), which `Mouse_HandleMessage` moves to the mouse's map
position on every `WM_NCHITTEST`; `World_Construct` makes it only after the graphics, the sound and the objects,
while the window is up already, so a message before that found no cursor (BUGS.md F43).

**The state bar** is a row of objects on layer 2000, created by `Player_ShowStateBar` (vtable slot 7)
and hidden by `Player_HideStateBar` (slot 8). The order in which they are created fixes what each one
shows: 0-9 the number of the bar slot (VID 4), 10-19 the texts (VID 8), 20 the marker (0x1c8), 21 the
0x1f2, 22 the VID 499, 23-32 the type icons (0x1c7), 33-42 the 0x1cf, 43-52 hp (0x1c9), 53-62 ammo
(0x1ca), 63-72 the behaviour (0x1cb), 73-79 the rest (0x1d0, 0x1c2, 0x1d5, VID 2 twice, 0x1f6,
0x1f7). `Player_SetPanel` adds objects 80-89 for the factory list (LocoFix adds a second row
after them, fix 22; the side tiles of fix 23 are separate objects, not in this list). `Player_UpdateStateBar` runs every
frame and picks the frame of each icon with `Object_SetDirection` (0x100 = a full turn): hp and ammo
from `Object_GetHp255`/`Unit_GetAmmo255`, the behaviour from `Unit_GetBehaveIndicator`, the type from
the `iconFrame` of the unit's weapon (`StateBar_SetUnitType`/`StateBar_SetVidType`: the direction
iconFrame x 256 / the nDir of VID 455's type, 50 in `objects.res`, so of the atlas's 54 frames 0-49 are reached;
turned back with `dirHalfStep` it is the same frame for an nDir up to 128 - mods.md "Icons"), the number from
the bar slot (a train car uses `Unit.slotNumber`, below 1 the last frame = no number). It also draws
the minimap (`Minimap_Draw`; a click on it moves the camera) and prints money (object 77) and the
game speed (76).
The player's flagman (army 0 only) and the object on it (+0x40) glow with the colour shift of CNST 20 of
`objects.res` (0x00DD00, green brightened), the object under the cursor with CNST 21 when it is the enemy's
(0x8C0059, red) or CNST 22 (0xDDDD00, yellow): `GameWorld_Run` gives it them every frame (`Object_SetGamma`),
and they are drawn on the picture's untinted palette ("Shared pictures and the armies' colours" above). The
two first are the sides' colours: on a map whose script gives the player another side's colour (editor-mission.md
"The player's side") LocoFix gives the flagman the glow of the colour army 0 shows and the enemy under the cursor
that of army 1's (`army_colours.cpp` `army_shows`; the loads at 0x423732, 0x42381d, 0x423912 and 0x42391c are calls):
the red player's train glows red (CNST 21) and an enemy under the cursor green (CNST 20); the yellow player's
train glows gold (0xC2DE0F, ours: CNST 22's yellow is the hover of a neutral object) and the black player's
neutral mid grey (0xF5F6DD, measured in the rig to show no colour cast and darker than the own hover: a dark shift would hide the train), the enemy red. Any other map gets the engine's. The
object under the cursor that is not the enemy's (CNST 22, loaded at 0x42391c, eax the object) is, since
2026-11-29, when it is the player's own (army 0), a lighter shade of the player's colour than the selected
train's on every side, the game's green too (other_highlight: pale green 0xE7C7E7, a light salmon red 0x9FFADC, a light amber 0xAAD205 - warmer and brighter than the neutrals'
lemon-pale yellow -, a neutral light grey 0xE3E5C8, lighter than the black side's selected grey; measured in the rig); the neutrals' and the
pirates' keep CNST 22. The mouse tip (VID 6) looks the same for every army.

**The minimap** (`src/LocoFix/minimap.cpp`, `BUGS.md` F26) is object 73 of the bar: VID 464
(`vid\464map.vid`, a 104 x 78 brass frame with a dark green inside; its menu box, `sizeX`/`sizeY`,
100 x 74), placed by `Player_ShowStateBar` in the bottom right corner of the view by the picture's
size (`viewRight - width / 2`, `viewBottom - height / 2`). There is no picture of the map: every
frame `Player_UpdateStateBar` takes the rectangle inside the frame (`Minimap_PlaceOver`) and
`Minimap_Draw` writes into the locked back buffer every rail point as one pixel (`Minimap_PutPoint`,
grey), in editor mode the terrain objects too, the units as 2 x 2 dots (`Minimap_PutDot`) and the
buildings and factories as 4 x 4 (`Minimap_PutBigDot`), each scaled by `mapWidth` / `mapHeight`
into the rectangle - by army: ours (trains, armed units, buildings, factories; planes and balloons in a
colour of their own) green, the enemy's the same kinds red, armies 2 and 3 only their trains, buildings and
factories, yellow (the money crates, army 3 in the campaign, are not drawn; on an editor map LocoFix draws
army 3, the pirates, a deep purple: editor-mission.md "The pirates for the player"; on a map whose script gives the
player another side's colour the player's dots take that colour and that army's ours - the red player's red and
the enemy's green, the yellow player's yellow and the neutrals' green, the black player's deep purple and the pirates'
green; the player's planes and balloons light yellow or light purple - `side_colours`, below), and brightens the view (`Graphics_BrightenRect`, a Direct3D quad that
multiplies the screen by 1.8: the rails in it turn white). The menu item under the cursor being VID
464 (`MenuNVidUnderCursor`) makes a left click move the camera there (`Minimap_Click`,
`SetPosition` mode 2; holding the button and dragging does not scroll, in the original either), a right click an order to that
map point (the mouse's map position is taken from the rectangle), and the cursor and mouse tip the
minimap's. The frame's opening is columns 8-97 and rows 9-73 of the picture; the engine's
rectangle starts at row 10 (one too low) and the view's highlight follows the camera 48 px past the
map's bottom (`boundsBottom` = map height + 50 - 2, so the map's last rows can come up over the
bar) - fixed in LocoFix. In LocoFix the minimap follows the interface's size ("The interface's
size" below) or the player's own choice: a row of ours on the game's settings page
(`game/maps/script/optfields.lgc`) keeps `MinimapSize` in the Players key like the sound settings -
"0" or absent = as the interface, "1"-"3" = that size ("1" is a fixed normal minimap under a bigger
interface - a script never released wrote "1" for NORMAL, so no player has it from before); read each time the bar is built, so it
applies from the next mission or when the Esc menu closes; a size is used only where it keeps the
frame clear of the bar's slots (228 px right of the screen's middle, times the interface's scale),
else the biggest that does. The bigger frames are VIDs 950 and 951
- the frame enlarged pixel by pixel (`patch_data.make_minimap_frames`), the menu box with it - put
into `World.vids[464]` while `Player_ShowStateBar` builds the bar, so the engine places it by its
own size; `MenuNVidUnderCursor` answers 464 for them, and the points, dots and the smallest
highlight (7 x 5 px) grow by the same step. The frame stands above the bar in the map's bottom right
corner, and the camera's room below the map is the engine's own at every size (the bar's height less
2, `status_bar.cpp`): the original frame hides the map's last 104 x 30 px there for good, a frame of
the interface's own scale the same in proportion (the bar is as many times higher), and a frame bigger
than the interface more - at the normal interface 208 x 108 px twice and 312 x 186 px three times, at
the interface twice 312 x 136 px for the frame three times (map pixels at the level's own zoom; under a
zoom the same window pixels). Until changes.md 445 a frame bigger than the interface let the camera go
below the map as far as the frame was high, so that it hid no more than the original's; below the map
the engine draws what it draws outside a map - the edge of the map's ground (flat lava on mission 13,
water on mission 8) or black (mission 17) - and that strip, across the whole view, was the price. The
held editor releases the state bar
(`Player_ReleaseLevel`) and draws its own bar, and its minimap through the same `Minimap_Draw` (editor-ui.md "The
minimap in the editor"); Run the level has the game's. The dots of armies 0 and 1
are colours of the exe (ours 0x4a95e0, planes and balloons the constant 0xff00ffd2; the enemy's 0x4a95d4, its
planes and balloons 0x4a95c8), of armies 2 and 3 0x4a95a0; `Minimap_Draw`'s six loads of armies 0 and 1
read LocoFix's copies (`side_colours`) and its two of armies 2 and 3 are a call (`other_army_color`): each
army's dot is the one of the colour it shows - read from the locomotive's (VID 5) `armyGamma`
(`army_side_colour`, `player_side`, `army_shows`, `army_colours.cpp`): with army 0 given another army's
colour (red 0xe83917, yellow 0xf40059, dark 0x2e451f) and that army none, the two swap; the black colour's dot is a deep purple
(0xff39156b, the editor maps' pirates' too: pure black and then a dark grey hardly showed on the dark green), the player's planes and
balloons light yellow (0xffffff90) or a lighter purple (0xff6a3fb0) - and the engine's otherwise, so maps that swap the sides by hand are covered as well and every
other map is drawn as before.

**The interface's size** (LocoFix `interface_scale.cpp`): the bar, its texts and the minimap at two or
three times their size on a big screen, the world still drawn one map pixel to one screen pixel. The
engine already sizes most of the bar by its pictures - the base at the bottom of the view by its
picture's height, the minimap in the corner and the money plate at the top by their pictures and
boxes, a text's letters by its font's box, hit-testing by each item's box (`Menu_Update`, the OBJ
record's sizeX/sizeY), and the camera's room below the map by the base's height - so the build makes
bigger pictures (`patch_data.add_interface_rows` / `make_interface_pictures`: every picture of the bar
and its fonts enlarged pixel by pixel, VIDs 1100 + i for twice and 1150 + i for three times, i the
place in `INTERFACE_VIDS`; their rows are the edition's own rows of the originals with the box times
the scale) and the engine places them itself. What the engine has as fixed numbers is ours in C++
with one scale factor: `Player_ShowStateBar` (`status_bar.cpp`: the slots around width / 2 - 225 with a
pitch of 41, the buttons, the lines, the texts from the view's right edge - every offset times the
scale; at the normal size the same VIDs at the same places and depths as the engine's), the factory
list (`depot_rows.cpp`: `World.vids[455/497/8]` name the bigger VIDs while `Player_SetPanel` makes the
list - an object is counted per VID (`Vid+0x358`), so its VID cannot be changed afterwards - and the
list's offsets from the first slot's icon are then multiplied), and the slot under the cursor
(`Player_HandleInput` divides the icon's distance by 41 three times; replaced at 0x431d6b by the same
with 41 times the scale). `MenuNVidUnderCursor` answers the original's number for a bigger VID, so the
bar's clicks, the scripts' `MenuVid()` and the mouse tips work unchanged; the icon atlas' army colours
(the scripts' `SetVid(455, VID_GAMMA + army, ...)`) are copied to its bigger copies whenever the bar is
built. A network match has no such script line (the local side is the match's, not a mission's): there
`army_colours.cpp` paints 455's armies 0 and 3 - the bar's look and the build choice - in the colour the
local army shows before those copies are made, and paints the picture each slot draws while the list is
up (`depot_rows.cpp`; changes.md 339). The choice is `InterfaceScale` "1"-"3" of the Players key (a row of ours on the settings page,
which offers only what the window takes: script function 207 `InterfaceSizeMax()`), read when the bar
is built and used only as far as the game's screen takes it: twice from 960 px of height and 1328 of
width, three times from 1440 and 1992 (the bar at most about a tenth of the screen's height, and the
minimap at the same scale clear of the bar's controls). The screen is the window also on a map smaller than
the window (mission 1's 1024 x 768, whose logical screen `screen_scaling.cpp` stretches to the window): its
interface is drawn apart from the map, at the window's pixels and in the window's layout, by the zoom's two
passes from the level's load on ("Zoom", a small map) - until 2026-12-02 it was drawn in the logical screen and
stretched with it, 1.4 times the size chosen on 1920 x 1080 whatever was chosen, and went to the chosen size at
the wheel's first notch (reported on Discord for v0.2.14-beta.2: the interface resized with the zoom). Only
where that view cannot be made (the zoom's hooks off, no surfaces) the interface is still stretched with the
screen and takes the size chosen divided by the stretch. A
texture the engine loads is at most 256 x 256 at 16 bits (`GroundVid_LoadImage` unpacks it into a
buffer of 0x20008 bytes - a bigger one overruns it), so the enlarged texture pictures (the icon atlas
455, the buttons 498/499, the message strip 449) have their tiles packed anew into sheets of that size.
A font picture is a 16 x 16 grid of cells, each a letter and a one-pixel grid line right and below
(`FontVidConverter_Load` cuts a sixteenth of the width and height less one), so a bigger font is made
cell by cell with the line kept one pixel. The messages, the objectives, the mouse tip and the cursor
follow the same scale (`interface_texts.cpp`): the message list steps its lines by the font's picture
height + 1 (`MessageList_ShowLine`, `_Scroll`, and `_Update` to find the clicked line), so a bigger font
is made s - 1 rows taller than its letters and that step comes out s times the original's; its x 20 and
y 5 and the click strip 10 px left of the text are times the scale (`MessageList_ShowLine` wrapped, the
strip's VID 449 swapped in `World.vids` while the engine makes it). A text switches its font by number
in the middle of a line (`<Font=16>`, the ESC byte: the messages' red, yellow and green), so while a text
in a bigger font is drawn (`Text_Draw`) the interface's font numbers name their bigger copies. The mouse
tip (`MouseTip_Update`, font VID 6, 5 px right of and 10 px above the cursor) is made in the bigger
font with those offsets times the scale while the bar is up in play (its place laid out again the engine's
way - flipped below the cursor at the top, held at the right edge - so a bigger tip stays on the screen); the menus and the held editor keep
the normal one. The cursors (`Cursor_Show`, Windows `.ani` files through `LoadCursorFromFileA` at the
system's size; every one is a 32 x 32 picture) are loaded with `LoadImage` bigger - Windows scales the
picture and its hot spot together - while the play bar is up at that scale: not s times but 1.5 times at
twice and 2 times at three times (48 and 64 px; the arrow's hot spot 6,5 of 32 x 32 is 12,10 of 64 x 64),
never smaller than the system's cursor (`SM_CXCURSOR`, 48 at a Windows scale of 150 %), so the two scales
are not multiplied. Until 2026-12-02 they were s times, 96 x 96 at three times, and the maintainer found the
cursor huge at 2560 x 1440 (changes.md fix 116). They are loaded at the normal size again when the bar is hidden or given up (the menus,
the end screens, the held editor, TAB), as the mouse tip. A size changed in the Esc menu clears the
message lines still on the screen at the next message (moved by the new step they would overlap, and a
click would find a line never written). The list takes its numbers from the last bar's scale, so with the
bar hidden at a mission's start (TAB remembered) the objectives come at that scale - at the game's start the
normal one - and the first message after the bar is built at another scale clears them. With the bar hidden, a click on a factory makes
`Player_SetPanel(2)` build the bar itself and then the list in the same call; the list takes the scale
that bar gets. Messages are one line each, with no wrapping: the longest
objective is 48 letters (German), the longest event message 44 - 1728 px at three times, inside
2560. While the settings page is open its preview (`menu_version.cpp`) shows the bottom of the window as
the game will lay it out there: the bar at the interface's size across the window (`vid\barpreview.bmp`,
`patch_data.make_bar_preview`: the bar's own pictures laid out as `Player_ShowStateBar` lays them out on a
screen 3840 px wide, the middle of it enlarged pixel by pixel - it matches a 1x screenshot of the game's
bar within the 16-bit colours' rounding) and the minimap's frame at its size on it in the corner.
The editor's own interface has a size of its own (`EditorInterfaceScale`, the page's **EDITOR INTERFACE**
row, script function 208) with the same rule for what fits, drawn by our code, not the engine's; the same
table of bigger VIDs holds its pictures too (1123-1135, 1173-1185) - editor-ui.md "The interface's size in
the editor".

**Zoom** (LocoFix `zoom.cpp`, `zoom_view.cpp`, working.md "Zoom with the wheel"): the mouse wheel in play
draws the map bigger or smaller, the interface at its own size (in the map editor too, with the editor's
interface drawn in the second pass: editor-ui.md "Zoom in the editor"; a level the editor runs zooms as play). A zoom z (window pixels per map pixel) is a
logical screen of the window / z, at most the map on each axis, made between two frames (`screen_set_view`:
the back, z and depth surfaces of that size, also in full screen, the screen size and `Graphics_SetViewport`;
the fog texture big enough, `fog_buffer_cover`), and the camera put with `SetPosition` so that the map point
under the cursor stays under it. In play the zoom goes out only until the map fills the window
(`zoom_view_cover`: the bigger of window / map on the two axes), so the view is within the map on both axes
and `SetPosition`'s limits keep it there, as at the level's own zoom - nothing beyond the map's edges is shown
(issue #24; before, the last steps out were within the map on one axis only and the whole map, with black
beside or below the map); the held editor goes out to the whole map, its camera past the edges anyway (editor-ground.md
"The map's frame"). A small map - smaller than the window on an axis, so its logical screen is the map's and
`screen_scaling.cpp` stretches it to the window (mission 1 on 1920 x 1080: 1024 x 768 shown 1.40625 times, black
beside it) - has its own zoom as a view from its load on (`zoom_view_level_loaded`, `g_own_view`): the same
logical screen and the same nearest-pixel stretch into the same part of the window as before, the interface in
the second pass at the window's size and in the window's layout, so it has the size chosen at every zoom and
does not move or resize when the wheel is turned. The scripts get the window's size from the first call
(`ScreenX`, `ScreenY`), nothing is moved or built again. The whole map is then on the screen as big as the
window takes, the wheel goes only in from there (the farthest view is the map filling the window, which is
closer than that), and the bar, the minimap and the money plate stand at the window's edges, over the black
where the map leaves some. Not the menus' scenes (the old-format maps `logo.map` and `menu.map`: the intro and
the main menu, laid out for their 1024 x 768 screen and stretched whole) - `level_current_format` in editor.cpp
tells them apart. The frame is drawn in two passes. The interface is every object of class
FRAME (10) or TEXT (0x13): `Frame_Construct` (0x40c4d0) puts each on `World.menu`, and a text's constructor
calls it (`GameWorld_CreateObject` case 0x13) - the bar, the minimap's frame, the money plate, the messages,
the mouse tip and the scripts' texts (`PrintFile` is `CreateTextFromFile`; l01's
`PrintTextAtCenterAndBottomFromFile` draws nothing). They are drawn from the same layer lists as the world;
the world pass is `Graphics_DrawScene` without them (the culling test at 0x41faf2 and the shadow test
`view_culling.cpp` replaces, and the draw call of layers 0 and 7, 0x41fbe0, which have none, ask
`zoom_draw_filter`). After Direct3D's `EndScene` the logical picture is stretched into the window-sized back
buffer - a Blt at a whole zoom (2 and 3: dgVoodoo's Blts are nearest-pixel, exact big pixels), else a Blt into a
texture drawn as one linear-filtered quad (vertices at -0.5: pixel for pixel at zoom 1, checked); zoomed in, the
Blt enlarges the picture k = ceil(2z) times pixel by pixel first (at most 8192 on a side and 4096 x 3072 texels,
the texture made bigger only when a step is reached, not in a glide), so the quad's filter blends a map pixel's
edges over at most half a window pixel and the rest of it stays sharp - a plain filtered stretch blended every
pixel with its neighbours over z window pixels and the whole picture looked soft (issue #22); zoomed out it
stays the plain one (dgVoodoo tells the game its textures go up to 2048 x 2048 but makes and draws bigger ones) -
and the interface's pass draws layers 2-10 again with
only those objects at the window's size. Its software sprites (layers 2-4, 10) go into a system-memory
overlay put on with a colour-keyed Blt, their depth buffer is memory of ours (`depthBits` / `depthPitch`: the
engine locks only when they are 0), and the hardware z-buffer is cleared to the engine's empty value (0x3ff)
for its Direct3D items; without a depth copy the order stands in for the depth test (the interface's items are
flat, z 2000-2005: software sprites up to the highest z of the Direct3D ones before them, the rest after -
the bar's numbers, VID 4 and 8 at z 2005, over the type icons of VID 455 at 2003). Locking the window-sized
picture for the software sprites instead cost dgVoodoo a GPU sync and copies each time: 16-17 ms a frame at
1920x1080 against about 3.3 ms this way (the test rig's virtual adapter). `Minimap_Draw` (0x405800) is
called by `Player_UpdateStateBar` in the update, after the frame's drawing: under a zoom its rectangle is
kept and it is drawn in the interface's pass, its highlight from the world's view and after the overlay, so it
brightens the dots as before. `Graphics_DrawEffects` (the fades, the nuke's flash, the snapshot of
`Effect` 5) runs its timing in the world pass but draws in the interface's, over the whole window, as the
original covers the bar; the scroll effect moves the camera and runs only in the world pass. A frame drawn in one
pass on a view bigger than the window (a menu's first frame, before its window-sized screen comes) has the
fade-in run alone with the view cut to its snapshot, the window's picture at the window's size: its 256 x 256
pieces are copied out of the snapshot over the view, and those past it failed (`TEXTURE: 0x88760096 Couldn't
copy from surface` in `error.log`, 80 lines for the Esc menu over a 3072x2132 view at 1920x1080) and were never
drawn; the other effects follow with the view as it is. The mouse: the
engine's cursor stays logical (`WM_NCHITTEST` mapped) for world picking, orders and edge scrolling;
`Menu_Update`, `MouseTip_Update` and `Player_UpdateStateBar` (the minimap's hover and click) get it in the
window's pixels, and the minimap's right-click order its rectangle in logical pixels (0x431fce: the engine
takes the map point as (screenX - left) * map / width). The bar is built with the screen and the view set to
the window's (so it has the window's layout and the interface's scale) and again when a zoom view starts or
ends; the camera's room below the map is its height / z in map pixels - only what of it stands over the map's
picture: a small map shown whole and less high than the window has black below its picture, which the bar covers
first (`zoom_view_below`; changes.md 445). Script functions 119 `ScreenX` and 120
`ScreenY` and `MenuLoad` give the window's size under a zoom view, as on a map as big as the window, so the
scripts' texts and the menus are laid out as at zoom 1; a menu up gets a window-sized screen drawn in one
pass. Edge and arrow scrolling move the camera in map pixels a frame; `World_UpdateScroll`'s move
(`SetPosition` at 0x41cb3f) is taken 1 / z times as far, so it is as fast on the screen at every zoom (not
while the camera follows the flagman). The wheel is the engine's own `Mouse+0x04` (`World+0x234`), stored by
`Mouse_HandleMessage` and cleared by `Mouse_BeginFrame`; nothing in a mission read it before. The bar built
again when a zoom view starts or ends goes through `Player_SetPanel`, which plays the panel's click (SFX 109,
0x42f27f) whenever the panel changes; that call is left silent while the bar is rebuilt, so a zoom makes no
sound (a click on a slot still plays it). The surfaces are made with room for two notches more out and kept
while they are big enough and at most 2.5 times the view's area, so a run of notches makes them once; after
lost surfaces (`lost_surfaces.cpp`) the view's surfaces, texture and overlay are made anew before the next
frame. At the level's own zoom none of this runs: every hook passes the engine's call through.

**Panels** (`Player.panel`, `Player_SetPanel`): 0 the unit bar, 1 the cars of the flagman train, 2 the
build list of the flagman factory, 5 the queue of that factory, 6 hidden. The ten bar slots
(`Player.barUnits`) are filled by `Player_AddBarUnit` (0x4309a0, vtable slot 10; Ghidra names the
slot `NoOp` where the caller holds a `PlayerBase`): a factory goes to slot 0 when it is free, anything
else - and a factory when slot 0 is taken - to the first free slot of 1-9, none when they are all taken. It
is called for a factory made or loaded (`Depo_Action` acts 0x51 and 200) and for one whose army changes (act
0x61: a capture, so a factory taken during play gets the first free slot after the trains), and for a
locomotive made or loaded (`Engine_Action` 0x51 and 200) and a new one (`Train_Update`). `Player_SetBarSlot`
moves one: `Ctrl`+1..9 puts the flagman there (the engine reads Ctrl, VK 0x11, not Shift; slot 0 has no such key), swapping with the slot's unit (a train car puts its
locomotive; only a train); 0..9 alone make a slot the flagman again (`Player_HandleHotkey`). The digit drawn
on a slot is its number and its key. LocoFix draws the unit bar's factories first without changing a slot,
its digit or its key (`bar_order.cpp`, changes.md 581).

**The factory panels** list the buildable units of the flagman (`Depo`, VID 102 and the stations - the
`Unit.items` of the OBJ record). Every entry shows its function key (`F1`..`F12`, `[` and `]` for the
two extra units) and its price, the build time in seconds. `Player_CanBuild` refuses an entry at
`VID_MAXUNIT`/`VID_MAXUNITARMY` (it counts the same VID in the queue of every factory on the map) and
`Player_CanAfford` needs money for the build time - only the difference to the entry that is being
replaced while it is picked. A click on an icon and the function keys add or replace an entry
(`Player_HandlePanelAction`, `Depo_AddToQueue`...); the picked entry is edited from panel 5 (pause,
up, down, remove). The picked entry is `Player.queueEntry` (+0x30, -1 none), a number in the flagman's queue: in
the original only a click on the queue set it or put it back to none, so it stayed when a finished unit moved the
later entries up, when another unit was selected and when the level ended (`BUGS.md` F58); LocoFix
(`depot_rows.cpp`, with `factory_log.cpp`'s `Depo_ReleaseUnit` hook) keeps it on its unit or drops it. `StateBar_DrawUnitIcon` draws an entry. An icon's army is its state: 3 buildable, 2
not (greyed; `Player_HandlePanelAction` refuses its click and key by it), 1 an empty slot - decided only by
`Player_SetPanel`; `Player_UpdateStateBar` draws the queue every frame but never the list, so in the
original the list kept the state of the moment the factory was selected (`BUGS.md` F34). LocoFix
(`depot_rows.cpp`) gives every icon the army `Player_SetPanel` would give it now after each
`Player_UpdateStateBar`, makes the panel again when the factory's list changes while it is open, and shows
an editor map's limits and units that come later (editor-mission.md "A factory's build options"). The
price's font (VID 8, `fonts\font-UnitNumbersOnScreen.bmp`) has only the digits, `F`, `[` and `]`; every
language pack adds `/` and `:` to its copy (build.md "The Czech letters", the signs).

**Messages**: `Player.messages` is a `MessageList` (`MessageList_Construct`, vtable 0x47571c): three
lines, the text in the message font (VID 14) with a clickable strip (VID 449, `vid\449.vid`, 30x21)
under it for a message that has a place on the map - a click moves the camera there
(`MenuNVidUnderCursor`). Script 114 `MessageText` (`MessageText`, `Player` vtable slot 9, forwards to
`MessageList_Add`) queues a message; it waits `Options.messageTime` (CNST 25) ms before
`MessageList_Update` shows it on the bottom line (`MessageList_ShowLine`, SFX 106), and the lines move
up every 15 s without a message or when the bottom line is still busy. `Player_ObjectDeleted`
(slot 1) takes a deleted object out of the lines, `Player_ReleaseLevel` clears the list.
