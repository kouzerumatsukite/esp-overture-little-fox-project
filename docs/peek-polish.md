# Peek! • The Telltale Tail

## Polish roadmap

[Replay scenes and keep review notes](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/roadmap/) or [open the scene editor](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/studio/#scene).

**Start with the windmill at 00:08.** It gives the bridge a sense of movement before the chase takes over. Try one change at a time, then compare it with the same eight seconds of [Peek v3](../studio/projects/peek.tlfs.json) at normal speed and at 128×48.

If you plan to compare firmware performance, record the v3 measurements in section 4 before editing.

Times run from the start of the show. In Studio’s **Scene** tab, select the scene named on the task and subtract its start time. For example, 00:28.75 is 4.75 seconds into `alibi`. Check a box once the change passes its replay check.

### 1. Bring the scenery to life

- [ ] **Turn the windmill** · `tiptoe` · 00:08–00:16
  Separate the sails from the [bridge panorama](../sheets/peek-places.png) and fill in the roof behind them. Rotate slowly around the hub. Watch the pan at 00:10 and the flying bush at 00:12.5. The axle stays fixed to the tower and the original sails never show through.
- [ ] **Animate the waterfall** · `alibi` · 00:24–00:32
  Try a short loop of falling highlights and foam confined to the pool. At 00:28.75, the firefly should still be the brightest moving point between the noses. At 00:29.5 the sneeze should draw the eye.
- [ ] **Let the bay shimmer** · `cheeks` · 00:32–00:40
  Offset two or three thin bands of reflected sunset. Keep the horizon and shore still. Watch the exchanged glance at 00:36.5 and the lean at 00:38.5. Neither silhouette should flicker, and the water loop should have no visible jump.

### 2. Give the foxes small reactions

- [ ] **Let the ears give Kouzy away** · `peek` · 00:00–00:08
  Try a single ear twitch as CutieDot calls at 00:02.5. Stagger their blinks. Kouzy still disappears behind the bush on “Just a bush.”
- [ ] **Sell the catch** · `slip` · 00:16–00:24
  Add a brief relieved blink or ear lift after the catch at 00:18.25. Scrub [Loose glasses](../studio/rigs/kouzy-catches-glasses.rig.json) through the handoff. There should be one pair of glasses throughout, with both paws meeting it.
- [ ] **Anticipate the sneeze** · `alibi` · 00:24–00:32
  Let Kouzy squint just before “CHOO!” and have CutieDot react a few frames later. Check the [two poses](../sheets/peek-duets.png) at 00:29–00:30. The firefly stays visible as it leaves and the recoil follows the sneeze.
- [ ] **Follow the telltale tail** · `tail` · 00:40–00:48
  Turn CutieDot’s gaze toward the firefly before the 00:45 reveal. Play it muted. The viewer should be able to follow the light to the tail before Kouzy pops up.
- [ ] **Settle after the high-five** · `encore` · 00:48–00:56
  Try a small delayed scarf or ear bounce on landing. Check paw contact near 00:49.75, the hug at 00:51.5 and the bow under the closing credit. Keep the paws together at impact and both feet planted for the bow.

### 3. Connect the scenes and sound

- [ ] **Carry the chase into the catch** · `tiptoe → slip` · 00:14–00:18
  Try matching Kouzy’s last running step to his first wobble onstage. The iris should clear before the glasses start slipping. Watch twice at normal speed to check for a jump in his position.
- [ ] **Carry the light across cuts** · `alibi → cheeks → tail` · 00:30–00:42
  Track the firefly through the cuts at 00:32 and 00:40. Match the exit and entry heights and direction, or give it a visible turn. The viewer should find the same light immediately after each transition.
- [ ] **Time the footsteps** · `tiptoe` · 00:08–00:16
  Place a few soft taps on visible bridge contacts. Leave CutieDot’s jump silent until landing. Listen with the tracker playing and check for a stray step after the cut.
- [ ] **Punctuate the sneeze and high-five** · `alibi + encore` · 00:29–00:31, 00:49–00:51
  Try a short puff at the recoil and a soft clap on paw contact. Compare with effects muted at the same volume. Keep the melody clear and check both cues in the exported MP4 and speaker output.

### 4. Check playback and share

- [ ] **Measure the cost of each pass** · `all scenes` · 00:00–00:56
  Record a v3 baseline before adding layers. Repeat with the same display mode, clock and filters. Log firmware FPS, `DRAW` and `TFT` percentages where available, audio gaps, firmware bytes and free RAM or stack margin. Recheck any new gap or slowdown at the same timestamp. Label emulator and board results separately.
- [ ] **Check all three display targets** · `all scenes` · 00:00–00:56
  On SSD1306, check the firefly against the waterfall in monochrome. On ST7735, check 128×48 and fullscreen for clipping and shimmer. On ILI9341, check the 320×240 output with 2× art for seams and framing. Record which modes were actually run and where.
- [ ] **Reopen and compare** · `all scenes` · 00:00–00:56
  Export the project and import it into a fresh Studio session. Compare the seven scenes with the edited original, especially the glasses, firefly and high-five. Confirm all cutouts load, credits remain legible, and the main cut still ends at 00:56 with audio.
- [ ] **Prepare the review** · `all scenes` · 00:00–00:56
  Update the Studio catalog if rigs changed. Export a small MP4 with sound and an eight-second before/after sample of the change. Push the branch and open a PR with the project, source art, measurements and outstanding hardware checks.

### 5. Optional encore

- [ ] **Swap the hiding places** · `alternate ending` · 00:56+
  Storyboard a bonus shot of CutieDot hiding with her cyan halo peeking over the bush. Kouzy spots it and quietly points. Try it as a separate cut so the 56-second version and music stay intact.

## Current baseline

The local v3 cut has seven eight-second scenes. The bridge chase, glasses catch, firefly, bay glances, tail reveal, high-five, hug and bow are already animated. Preserve those cues while polishing.

| Evidence | Local v3 result |
| --- | --- |
| Studio | 13 sampled frames matched after export and reimport across all seven scenes. |
| Preview | 56 seconds, 480×240, 16 fps with AAC audio. This is the video export rate. |
| Renderer | Full show rendered on the color host at 128×48 plus captions. |
| ST7735 | Compiled color image of 975,544 bytes, about 953 KiB. |
| Still open | OLED and ILI9341 playback, firmware profiling, physical panel checks and the follow-up PR. |

For each comparison, note the build, display mode, time, observation and decision. Use [the TFT monitor guide](color-prototype.md#recording-the-tfts) to interpret the counters. A video export alone cannot establish firmware FPS.
