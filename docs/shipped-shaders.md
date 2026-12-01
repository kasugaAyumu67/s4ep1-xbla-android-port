# Shipped shader storage (Android)

The first time the game draws with a shader or pipeline, the phone translates it and compiles it. Doing that during
play causes hitches. The fix is to ship what the game needs, so the phone creates it at start-up instead.

## What is shipped

Two files per title, made on a phone during a play session:

- `<title>.fbo.vk.xpso` or `<title>.fsi.vk.xpso`: the pipeline descriptions the game used (driver independent).
- `<title>.xsh`: the translated shader ucode (driver independent).

They live in `files/cache/shaders/shareable/` on the phone. They are NOT part of the APK or the repo: they are derived
from the game, like `default.xex` and `data.cpk`. The VkPipelineCache (the driver's compiled blob) is not shipped: it
depends on the phone's driver and is made on each phone.

## How to make them (one play session)

1. Install the build with the fixes of this change and play the levels you want to cover (the title screen, a stage,
   the special stage). Every pipeline the game creates is written to the storage files.
2. Close the app normally (Back out of the game or use the system close) so the writer flushes.
3. Copy the files from the phone (`files/cache/shaders/shareable/`, with a file manager or USB) to a folder called
   `shipped_shaders` next to the game (`game_root/shipped_shaders/`), keeping both `.xpso` and `.xsh`.
4. Start the game again. The log should show, in order:
   - `[shaders] copied the shipped ... to the cache` (once, the first start);
   - `Pipeline storage ...: N descriptions on disk` with N close to the number of pipelines of the previous session;
   - `Created N graphics pipelines from Vulkan storage` (the start-up creation).

## What to check in the log

- During play, `Creating graphics pipeline state` should stop, or be far fewer than before (the last test had 102 in
  play, after two minutes).
- The start-up creation takes time before the title screen; that time is the price, and it is paid once.

## Caveats

- The files are tied to the build: a new shader library or renderer change needs a new session to regenerate them.
  A stale file is ignored for the pipelines it cannot use (the game checks each description).
- The copy replaces a cache file only when the shipped one is larger.

## The "Compiling shaders" screen

At start-up, the stored pipelines are created on their own thread while a progress screen shows
`Compiling shaders... done / total`. The game starts when they are done. The screen only appears when there are
stored pipelines to create: a first start with no shipped cache and no earlier session shows nothing.

Limit: the screen can only compile what is known. A shader or pipeline the game has never used (no shipped cache, no
earlier session on this phone) is not in the list yet, so it still compiles during play the first time it is needed.
A play session through every stage fills the list; the shipped cache lets a new phone start with it complete.
