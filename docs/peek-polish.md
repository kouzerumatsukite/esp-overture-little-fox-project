# Peek! • The Telltale Tail

## Polish roadmap

[Replay scenes and keep review notes](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/roadmap/) or [open the scene editor](https://kouzerumatsukite.github.io/esp-overture-little-fox-project/studio/#scene).

**Next: the playback checks, on a real board where possible.** The scenery moves already, and the foxes react. Try one change at a time, then compare it with the same eight seconds of [Peek v3](../studio/projects/peek.tlfs.json) at normal speed and at 128×48.

For new character artwork, start with the asset inventory and hiding kit in section 6. If you plan to compare firmware performance, record the v3 measurements in section 4 before editing.

Times run from the start of the show. In Studio’s **Scene** tab, select the scene named on the task and subtract its start time. For example, 00:28.75 is 4.75 seconds into `alibi`. Check a box once the change passes its replay check.

### 1. Bring the scenery to life

- [x] **Turn the windmill** · `tiptoe` · 00:08–00:16
  Separate the sails from the [bridge panorama](../sheets/peek-places.png) and fill in the roof behind them. Rotate slowly around the hub. Watch the pan at 00:10 and the flying bush at 00:13. The axle stays fixed to the tower and the original sails never show through. Done: **Windmill sails** is its own picture and turns three quarters of a circle in the scene.
- [x] **Animate the waterfall** · `alibi` · 00:24–00:32
  Try a short loop of falling highlights and foam confined to the pool. At 00:28.75, the firefly should still be the brightest moving point between the noses. At 00:29.5 the sneeze should draw the eye. Done: the **Waterfall** rig, eight pictures of falling streaks with foam and a wobbling reflection. The firefly stays the brightest moving point.
- [x] **Let the bay shimmer** · `cheeks` · 00:32–00:40
  Offset two or three thin bands of reflected sunset. Keep the horizon and shore still. Watch the exchanged glance at 00:36.5 and the lean at 00:38.5. Neither silhouette should flicker, and the water loop should have no visible jump. Done: the **Light on the bay** rig, three sets of ripples that brighten one after the other in a loop of three seconds. Horizon and shore are not touched.

### 2. Give the foxes small reactions

- [x] **Let the ears give Kouzy away** · `peek` · 00:00–00:08
  Try a single ear twitch as CutieDot calls at 00:02.5. Stagger their blinks. Kouzy still disappears behind the bush on “Just a bush.” Done: the **Kouzy ears in the bush** rig. Ears and halo stay out of the bush from 00:03.5 to 00:04.4, and one ear twitches at 00:04.
- [x] **Sell the catch** · `slip` · 00:16–00:24
  Add a brief relieved blink or ear lift after the catch at 00:18.25. Scrub [Loose glasses](../studio/rigs/kouzy-catches-glasses.rig.json) through the handoff. There should be one pair of glasses throughout, with both paws meeting it. Done: once he has them he closes his eyes and breathes out (00:19), with a second short blink after it.
- [x] **Anticipate the sneeze** · `alibi` · 00:24–00:32
  Let Kouzy squint just before “CHOO!” and have CutieDot react a few frames later. Check the [two poses](../sheets/peek-duets.png) at 00:29–00:30. The firefly stays visible as it leaves and the recoil follows the sneeze. Done: Kouzy squints for the last third of a second, and CutieDot jumps an eighth of a second after “CHOO!”.
- [x] **Follow the telltale tail** · `tail` · 00:40–00:48
  Turn CutieDot’s gaze toward the firefly before the 00:45 reveal. Play it muted. The viewer should be able to follow the light to the tail before Kouzy pops up. Done: in the **CutieDot follows the light** rig she looks up at the firefly, leans in and points on “TAIL!”. When Kouzy pops up, she giggles behind her paw.
- [x] **Settle after the high-five** · `encore` · 00:48–00:56
  Try a small delayed scarf or ear bounce on landing. Check paw contact near 00:49.75, the hug at 00:51.5 and the bow under the closing credit. Keep the paws together at impact and both feet planted for the bow. Done: both land laughing, with a small second hop. Heads, scarf ends and halos follow a moment after the body.

### 3. Connect the scenes and sound

- [x] **Carry the chase into the catch** · `tiptoe → slip` · 00:14–00:18
  Try matching Kouzy’s last running step to his first wobble onstage. The iris should clear before the glasses start slipping. Watch twice at normal speed to check for a jump in his position. Done: the iris opens on an empty stage, he comes running in with the scared face, skids and wobbles, and that is what shakes the glasses loose.
- [x] **Carry the light across cuts** · `alibi → cheeks → tail` · 00:30–00:42
  Track the firefly through the cuts at 00:32 and 00:40. Match the exit and entry heights and direction, or give it a visible turn. The viewer should find the same light immediately after each transition. Done: the firefly stays in view at the same spot through both cuts, flying on to the bay and leading CutieDot into the garden, and her glow shows at 128×48 too.
- [x] **Time the footsteps** · `tiptoe` · 00:08–00:16
  Place a few soft taps on visible bridge contacts. Leave CutieDot’s jump silent until landing. Listen with the tracker playing and check for a stray step after the cut. Done: both foxes step once per beat, with **Tip** and **Toe** on each step until CutieDot stops at 00:11.5. The bush pops off on the beat at 00:13, and her landing has the next sound.
- [x] **Punctuate the sneeze and high-five** · `alibi + encore` · 00:29–00:31, 00:49–00:51
  Try a short puff at the recoil and a soft clap on paw contact. Compare with effects muted at the same volume. Keep the melody clear and check both cues in the exported MP4 and speaker output. Done: **Achoo** begins just before 00:29.5 and **Clap** falls on the first contact at 00:49.7. Checked by level and timing in the PC build, not yet by ear on a speaker.
- [x] **Hit harder** · `tiptoe → encore` · 00:12–00:51
  Every shot was a medium one. Done: eleven close-ups with thirteen faces from [Kouzy](../sheets/kouzy-poses.png), [his portraits](../sheets/kouzy-faces.png) and [CutieDot](../sheets/cutiedot-poses.png) that were not in the film yet, with impact lines, flashes, camera shakes and four new sounds (bam, whoosh, shiver, shock). Each is its own `hit-…` rig in the catalog, so it can be used again.
- [x] **Wake up the opening and the ending** · `peek + encore` · 00:00–00:07, 00:54–00:56
  Less than 5 % of the picture changed from one moment to the next in most of these seconds. Done: the film opens on [eyes in the dark leaves](../studio/rigs/hit-bush-eyes.rig.json) that blink and look around (glasses, pupils, eyelids and leaves are separate parts), then PEEK!, a curious CutieDot, [shh](../studio/rigs/hit-kouzy-shh.rig.json), a [suspicious CutieDot](../studio/rigs/hit-dot-doubt.rig.json) and a [sweating bush](../studio/rigs/hit-bush-sweat.rig.json) at "Just a bush.", and CutieDot pops up for a last peek after the bow. The blush is darker and the TAIL! burst sits behind the tail, for the OLED. The faces come from two sheets made for this, [Kouzy peeks out](../sheets/kouzy-peeks-out.png) and [CutieDot portraits](../sheets/cutiedot-portraits.png). All sixteen are in the catalog, in [Kouzy in the bush](../studio/rigs/kouzy-in-the-bush.rig.json) and [CutieDot portraits](../studio/rigs/cutiedot-portraits.rig.json).
- [x] **She knew it all along** · `peek` · 00:02.5–00:08
  Done: [CutieDot searches](../studio/rigs/cutiedot-searches.rig.json) with eight new poses ([sheet](../sheets/cutiedot-searches.png)): she calls, looks around, stands on tiptoe, tilts her head and leans into the bush while the camera moves in. Kouzy pops up only when she looks away. Then the bush tiptoes off behind her back, and [she knew it](../studio/rigs/hit-dot-knew.rig.json): "Sure it is."
- [x] **A bush that acts, and wears his glasses** · `peek + tail` · 00:02.5–00:08, 00:40–00:48
  Done: [Kouzy hides](../studio/rigs/kouzy-hides.rig.json) with bush, twitching ears, eyes, glasses, legs, halo and leaves as parts ([sheet](../sheets/kouzy-hides.png), [with feet](../sheets/kouzy-hides-feet.png)). When CutieDot calls him he [ducks so fast](../studio/rigs/hit-kouzy-panics.rig.json) that his glasses stay outside, on the bush. The same bush [comes back](../studio/rigs/kouzy-hides-again.rig.json) in `tail`. A face put together from [parts](../sheets/kouzy-parts.png) and [expressions](../sheets/kouzy-expressions.png) looked stiff, so the film uses only the glasses and eyes from those; the whole [puppet](../studio/rigs/kouzy-puppet.rig.json) is in the catalog.
- [x] **Everybody stays on their side** · `all scenes` · 00:00–00:56
  Kouzy stood on the left in five scenes and on the right in two. Done: he is always on the right now and CutieDot on the left, and the bush tiptoes off in the direction of the chase. The bush on the bridge has the loose glasses too, with bigger eyes in front of them so they show at 128×48; he looks back at her, blinks and looks ahead.
- [x] **Plant a new garden** · `peek + tail` · 00:02–00:08, 00:40–00:48
  The soft meadow looked plain next to the other places. Done: a [cherry garden](../sheets/cherry-garden.png) at dusk in [five layers](../sheets/cherry-garden-layers.png) (sky, hills, lanterns and flowers, trees, grass), each at its own depth, with [lantern light](../studio/rigs/lantern-light.rig.json) and a slow camera move in the opening. Behind a close-up that fills the screen, the layers are hidden: the film is the same picture for picture, and the chip draws the opening at 41 pictures a second instead of 28.
- [x] **Give every place depth** · `tiptoe + alibi` · 00:08–00:16, 00:24–00:32
  Done: the [mill bridge](../sheets/mill-bridge-layers.png) and the [moonlit hollow](../sheets/moonlit-hollow-layers.png) are layers too, with [turning sails](../studio/rigs/mill-sails.rig.json), [running water](../studio/rigs/hollow-water.rig.json), and [falling petals](../studio/rigs/falling-petals.rig.json) in the garden. Eighteen [props](../sheets/scenery-props.png) are in the catalog as [Scenery props](../studio/rigs/scenery-props.rig.json). The sheets were cut with a magic wand: only background that is connected goes, so similar colors inside a drawing stay.
- [x] **Tip. Tip. Toe.** · `tiptoe` · 00:08.5–00:11.5
  Done: the caption grows by one word with every step. Two lines of the story without a speaker that meet and begin the same way now go on, instead of being typed again.
- [x] **New legs for the race** · `tiptoe + encore` · 00:13–00:16, 00:48–00:49
  Done: [Kouzy](../studio/rigs/kouzy-dashes.rig.json) and [CutieDot](../studio/rigs/cutiedot-dashes.rig.json) run on jointed legs, twelve pictures to a stride and 30 a second, with the new drawings on top and a tail and scarf that wave. The same run carries them through the forest and onto the stage. Out of the bush he jumps with his paws up, and his legs run before he does.
- [x] **The big high five** · `encore` · 00:48–00:51.5
  Done: [they run up, hang in the air and CLAP](../studio/rigs/big-high-five.rig.json) in front of [rays](../studio/rigs/clap-rays.rig.json), and it blows both of them onto their bottoms. Kouzy's glasses land back on his nose.
- [x] **One pixel size, one palette** · every scene
  Done: the sheets came with pixels of very different sizes and with slightly different furs, scarves and boots. Every drawing of both foxes, and of the bush around Kouzy, is now on one grid (0.34 dots to a pixel at its usual size), in one palette for each, with a thin outline. Curves have in-between pixels, half way between crisp steps and a plain average. The big faces of the close-ups stay as they are.
- [x] **The proud bush on the bridge** · `tiptoe` · 00:08.6–00:12.5
  Done: he crosses [in the bush kit](../studio/rigs/kouzy-bush-bridge.rig.json) and his eyes tell the story: sly, happy, starry-eyed about his disguise, then he hears something, sweats, and looks anywhere but back. Each foot stays where it stands while the other one steps. His paws hold the bush up at the sides, apart from the legs that walk under it. When she says he has feet, the leaves snap shut and the foot in the air comes down very, very slowly.
- [x] **La la la** · `tiptoe` · 00:10.5–00:12.5
  Done: the bush stops and looks back, very slowly, and [CutieDot is just standing there](../studio/rigs/cutiedot-pretends.rig.json), humming. He is relieved, and she goes on sneaking.
- [x] **A slip in time with the song** · `slip` · 00:18.3–00:20.5
  Done: [the branch snaps](../studio/rigs/branch-snaps.rig.json) exactly when the long note begins. He falls in slow motion while it falls, and lands when it is at its lowest. Then he skids on, and the song waits (`pause 40-56`) while he looks for his glasses.
- [x] **The hero has his own sounds** · `slip` · 00:23.8–00:26
  Done: a slam, a gleam, a slash, a ting, a flourish and a fanfare, which a needle scratch cuts off.
- [x] **What goes up** · `slip` · 00:26–00:32
  Done: a silence, a whistle, and the other half of the branch [comes back down](../studio/rigs/branch-returns.rig.json) on the hero's head. On that bonk the song goes on from where it stopped. CutieDot is worried, tries to hold it in, [bursts out laughing](../studio/rigs/hit-dot-haha.rig.json), and needs a while to calm down.
- [x] **No more colour steps** · every close-up
  Done: the rings and stripes behind the close-ups, the hero's sky, the sunset in the clearing and the light around the firefly melt into each other in a pixel dither.
- [x] **Words that act** · every scene
  Done: CutieDot's words stand on the left, Kouzy's on the right, and what belongs to both in the middle. Every line comes with its picture: "Sure it is..." is said slowly to her knowing face, "That bush has feet..." leads to AHA! and AAAAHHH!!, "Run!" and "Wait for me!" are left behind by whoever runs, "Perfectly... calculated!" stands perfectly still, "Ow!" falls when he does, and the last PEEK! belongs to the last peek.
- [x] **One size for his glasses** · `peek`, `tiptoe`, `tail`
  Done: his glasses and his bush are measured against Kouzy himself, so they no longer shrink when he jumps out. Glasses, eyes, drop and the flying bush are on the same half-soft pixel grid as the foxes, and the older bush no longer slips in between at 00:04.5.
- [x] **The telltale tail swishes** · `tail` · 00:41.2–00:45.5
  Done: cut again with the magic wand from [his parts](../sheets/kouzy-parts.png), outline included. It [slips out of the bush, swishes from the base to the tip](../studio/rigs/telltale-tail.rig.json), and puffs up when she spots it.
- [x] **Perfectly... calculated!** · `slip` · 00:21.2–00:23.5
  Done: he trips, loses his glasses, and comes back as [the hero of a different show](../studio/rigs/hit-kouzy-protagonist.rig.json), from [his own sheet](../sheets/kouzy-protagonist.png). The picture slams shut, his glasses light up in the dark, a slash of light cuts it open and he glides in. The glasses glint, and only then he says it: "Perfectly", and "Perfectly... calculated!" with a burst. This one shot keeps its fine detail on purpose, while everything else is on the pixel grid.
- [x] **The bush wakes up** · `peek` · 00:00–00:02, 00:04–00:07.5
  Done: the opening is played by a [bush kit](../sheets/kouzy-bush-kit.png) with leaves that really open and close. [In the dark](../studio/rigs/hit-bush-wakes.rig.json) two sleepy eyes open, look around and have an idea, the paws come up, he ducks, and PEEK! His eyes are drawn by hand in nineteen feelings. In the garden [the same bush](../studio/rigs/kouzy-bush-kit.rig.json) is shocked, [worried](../studio/rigs/hit-bush-worries.rig.json), and very pleased with itself when it tiptoes off.
- [x] **Gone** · `tiptoe` · 00:14–00:16
  Done: both stay the same size during the whole chase. Kouzy speeds up and leaves the picture, CutieDot speeds up after him, and the camera only strolls behind until she is gone too. They leave a [puff of dust](../studio/rigs/take-off-dust.rig.json) where they take off.
- [x] **CutieDot, cut clean** · `tiptoe + tail` · 00:09–00:14.5, 00:40–00:47
  Done: her poses from the [older](../sheets/cutiedot-finds-out.png) [sheets](../sheets/cutiedot-sneaks.png) are cut again with a magic wand, with a new outline, a whole tail and the fur colour of the new sheets. She [creeps](../studio/rigs/cutiedot-sneaks.rig.json) low and leaning forward, one slow step on every beat: her weight goes over the front foot before the other one lifts, and [trots](../studio/rigs/cutiedot-trots.rig.json) through the garden in eight.
- [x] **Tiptoe, from the start** · `tiptoe` · 00:08.5–00:13
  Done: the camera looks at the walking bush first, then slides back and finds CutieDot behind it. [Leaves fall](../studio/rigs/step-leaves.rig.json) at every step, and the bush shivers when it is caught. Kouzy jumps out the way he [always did](../sheets/kouzy-caught.png): paws up in shock, curled up in the air, down on four feet, a tremble, and he is gone. Her gallop has all eight drawn steps now, from [her own sheet](../sheets/cutiedot-runs-four-feet.png).
- [x] **Running for his life** · `tiptoe + slip + encore` · 00:13.8–00:17.5, 00:48–00:49
  Done: Kouzy runs [on four feet](../studio/rigs/kouzy-gallops.rig.json). CutieDot [points, hides her mouth and holds her belly](../studio/rigs/cutiedot-finds-out.rig.json), [starts](../studio/rigs/cutiedot-starts.rig.json), runs [on two legs](../studio/rigs/cutiedot-runs.rig.json) and then [on four](../studio/rigs/cutiedot-gallops.rig.json). In the forest both are on two legs again, he looks back once more, and that is why he trips. She follows far enough behind to see it and brakes in a cloud of dust. Drawn for it: [his four feet](../sheets/kouzy-runs-four-feet.png), [his drop](../sheets/kouzy-drops-to-four-feet.png), [her start](../sheets/cutiedot-starts-running.png) and [her two-leg run](../sheets/cutiedot-runs-two-legs.png).
- [x] **Trip for real** · `slip` · 00:16–00:24
  Done: Kouzy runs on, stubs his foot, flies and [lands on his belly](../studio/rigs/kouzy-trips.rig.json) while the glasses spin through the air and bounce. He [cries](../studio/rigs/hit-kouzy-cries.rig.json), crawls, [puts them on and hops](../studio/rigs/kouzy-finds-glasses.rig.json). Body, halo and glasses are separate parts. All 32 poses of the four sheets ([trips](../sheets/kouzy-trips.png), [slips backward](../sheets/kouzy-slips-backward.png), [glasses back](../sheets/kouzy-glasses-back.png), [glasses back, sad](../sheets/kouzy-glasses-back-sad.png)) are in the catalog as [Kouzy slapstick](../studio/rigs/kouzy-slapstick.rig.json).
- [x] **Race along the bridge** · `tiptoe → slip` · 00:14–00:16.5
  Done: at "Run!" the camera is whipped along with the foxes, past mirrored hills and [roadside trees](../sheets/scenery-props.png) up to the edge of the forest, with treetops close by and [wind](../studio/rigs/wind.rig.json). The scene is 8.6 seconds long, so they keep running while the circle opens on the forest.
- [x] **Chase through the forest, and she cares** · `slip` · 00:16–00:24
  Done: the stage became a forest clearing at sunset, put together from [props](../sheets/scenery-props.png) and the sky and mountains of the [mill bridge](../sheets/mill-bridge-layers.png), and the camera races with the foxes until Kouzy trips over a branch. [CutieDot](../studio/rigs/cutiedot-cares.rig.json) chases him, brakes, gasps, kneels, reaches out and hides a giggle, with new lines. Her eight poses ([sheet](../sheets/cutiedot-worries.png)) are in the catalog as [CutieDot worries](../studio/rigs/cutiedot-worries.rig.json).
- [x] **Let the bay and the finale breathe** · `cheeks + encore` · 00:32–00:40, 00:51–00:56
  Done: [by the bay](../studio/rigs/two-by-the-bay.rig.json) heads, tails and halos are loose parts, a star falls unseen, and [a sea of lights](../studio/rigs/sea-of-lights.rig.json) rises when they cuddle. The finale has [a real hug and a happy goodbye](../studio/rigs/hug-and-goodbye.rig.json), and Kouzy runs to the camera for the last shot.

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

### 6. Produce reusable character assets

These are proposed additions from a visual review of the 59-second v3 ST7735 firmware recording. The ranges below use the 56-second Studio cut, not the recording clock. Existing poses, rigs and effects may already cover part of each request: inventory them first and draw only the missing beats. This pass supplies reusable artwork for the acting and scenery passes above; it does not replace their replay checks.

- [ ] **A0 · Audit and plan the cutouts** · `all scenes` · 00:00–00:56
  P0 — Compare the current art, rigs and seven scenes against v3. Mark each requested pose as reuse, edit, new or unnecessary, with its source path and scene. Preserve the existing palettes, proportions, scarf, glasses and halo of both foxes; keep editable source sheets and existing import conventions. Do not duplicate a finished pose or create a second background set for this pass.
- [ ] **A1 · Kouzy's sneaky hiding kit** · `peek` · 00:00–00:08
  P1 — Target 8–12 useful poses/cutouts across ear-only peek, eyes-only peek, ear twitch, peering higher, compressing/crouching, ducking out of sight and guilty reappearance. Add a separate bush foreground mask where needed, so ears/eyes can be layered naturally; reuse the original meadow and bush artwork. Verify that the peek is legible even with no dialogue at 128×48 and on grayscale OLED.
- [x] **A2 · Walking bush and chase kit** · `tiptoe` · 00:08–00:16
  P1 — Add only missing beats for tiny tiptoeing paws under the bush, stop-and-freeze, startled acceleration, bush lift/release, stumble/recovery and CutieDot's surprised reaction. Keep the bush and character separable, with consistent foot and bush anchors. Check the bridge pan, foot contacts and the flying bush at 00:13; avoid visible feet sliding or a discontinuity when the disguise comes off. Done with five sheets cut into parts: [Kouzy sneaks](../studio/rigs/kouzy-sneaks.rig.json), [is caught](../studio/rigs/kouzy-caught.rig.json), [CutieDot sneaks after him](../studio/rigs/cutiedot-sneaks.rig.json) and [finds out](../studio/rigs/cutiedot-finds-out.rig.json). Compared in color at 128×48; the grayscale OLED still needs a look.
- [x] **A3 · Loose glasses interaction kit** · `slip` · 00:16–00:24
  P1 — Extend the existing Loose glasses rig rather than replacing it. Target 6–8 useful states: glasses absent, squint/search, reaching, catching, holding, fitting and adjusting, plus a relieved blink/glint if needed. Use a separate prop and stable paw/face anchors; never render a second pair during the handoff. Check the catch at 00:18.25 and the restored face at the end of the scene.
- [ ] **A4 · Sneeze and reaction kit** · `alibi` · 00:24–00:32
  P1 — Reuse the existing sneeze poses; fill gaps with nose twitch, squint, inhale/head lift, forward sneeze, recoil and embarrassed recovery. Add CutieDot's delayed flinch/blink and concerned recovery as needed. Keep puff/halo wobble separate from the artwork and retain the firefly's path. The gag should read with sound muted at 00:29–00:30.
- [ ] **A5 · Sunset duet micro-acting kit** · `cheeks` · 00:32–00:40
  P2 — Build on the existing back/side sitting duet: tail sways, looking toward one another, relaxed ear motion, shoulder-lean anticipation and settled cheek/shoulder contact. Maintain the shoreline silhouette, shared baseline, halo separation and scarf colors. Keep the firefly independent; verify the exchanged glance at 00:36.5 and lean at 00:38.5 without a pose pop.
- [ ] **A6 · Telltale tail kit** · `tail` · 00:40–00:48
  P1 — Separate exposed tail poses from the hidden body/bush where practical: gentle wag, suddenly still, quick tuck, guilty pop-up and CutieDot's pointing/discovery reaction. Preserve the firefly-to-tail reveal order and leave room for the existing large TAIL! caption. Check the reveal near 00:45 with dialogue muted; recognizably fluffy silhouettes matter more than small details.
- [ ] **A7 · High-five, hug and bow kit** · `encore` · 00:48–00:56
  P1 — Target 8–12 useful paired poses or reusable rig steps across approach, raised paws, high-five contact and recoil, open-arm anticipation, embrace/squeeze, release, bow and recovery. Retain the existing high-five, hug and closing bow as key poses. Establish a common ground/contact anchor so paws meet, feet do not slide, and tails/scarves do not intersect unexpectedly. Check 00:49.75, 00:51.5 and the credits.
- [ ] **A8 · Reusable effects and asset acceptance** · `all scenes` · 00:00–00:56
  P2 — Prefer existing effects and add only missing short transparent cutouts/loops for leaf shake/fall, footstep dust, sneeze puff, glasses glint, high-five sparkle, halo wobble, and optional hearts or tail motion accents. Keep effects and props independently reusable; do not bake dialogue or backgrounds into actor sprites. Import into Studio using the existing asset/rig pipeline, document frame order, intended cadence, bounds and anchor points; compare nearest and selected optional filtering at 128×48, plus the three panel targets. Attach before/after scene samples and asset/package byte deltas; run the playback/performance checks in section 4, distinguish emulator from physical board results, and fix any export, clipping, timing or audio regression before marking done.

**Space:** with the close-ups Peek! no longer fits the all-in-one ST7735 firmware (about 260 KB too much). It now runs from its movie folder (`./movie.sh`), where the color movie takes 1146 KB. The chip can look at 764 KB directly; the other 390 KB are the pictures that are seen least (rays, big faces), and they are [read in small pieces](espmovie-format.md#far-pictures) when it is their turn. In the emulator it runs at 40 to 72 pictures a second, and at 29 to 66 with antialiasing, without a gap in the sound. Two scenes that draw the same pictures keep them once (the garden in the opening and the tail scene, Kouzy in `slip` and `encore`). They also share 255 colors then, so the build measures the color loss and leaves a pair alone if it is too high. Close-ups cost about 390 KB together, mostly the faces.

Priority: P0 inventory first; P1 story-critical assets next (A1/A2 and A6 make one hiding family; A3/A4 and A7 can be delivered independently); P2 subtle acting and reusable polish afterward. Frame-count targets are estimates, not quotas. Keep the existing seven-scene story, music, cut timing and character identity unchanged. The asset PRs should be small, independently reviewable batches.

## Current baseline

The local v3 cut has seven eight-second scenes. The bridge chase, glasses catch, firefly, bay glances, tail reveal, high-five, hug and bow are already animated. Preserve those cues while polishing.

| Evidence | Local v3 result |
| --- | --- |
| Studio | 13 sampled frames matched after export and reimport across all seven scenes. |
| Preview | 56 seconds, 640×320, 30 fps with AAC audio, filmed again in Studio's full art after A2. This is the video export rate. |
| Renderer | Full show rendered on the color host at 128×48 plus captions. |
| ST7735 | Compiled color image of 975,544 bytes, about 953 KiB. |
| Still open | OLED and ILI9341 playback, firmware profiling, physical panel checks and the follow-up PR. |

For each comparison, note the build, display mode, time, observation and decision. Use [the TFT monitor guide](color-prototype.md#recording-the-tfts) to interpret the counters. A video export alone cannot establish firmware FPS.
