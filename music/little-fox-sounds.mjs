// A little box of sounds to begin with, for the Fox studio. Every sound is one macro of the ESP32 Macro Tracker, 120 steps a second, and the file
// opens in the tracker, too. studio/make-esptm.mjs writes it to studio/sounds/little-fox-sounds.esptm. Four steps of pitch are a semitone.
import {blankPattern, NOISE_TOP} from './engine.mjs';
const HZ = 120, r = Math.round, lim = (v, a = 0, b = 255) => Math.max(a, Math.min(b, r(v)));
// tone and noise are functions of the step: how much higher than the note, the width of the pulse, how loud; noise: 1 to 256, 0 = none
function sound(name, steps, {tone = () => 0, duty = () => 128, loud = () => 1, noise = () => 0}) {
  const n = Math.max(256, steps), at = f => Array.from({length: n}, (_, i) => f(Math.min(i, steps - 1))), hiss = at(i => lim(noise(i), 0, 256));
  return {name, loopstart: 0, loopend: steps, releaseMacro: null, rate: 1, pitches: at(i => lim(tone(i), -128, 127)), duties: at(i => lim(duty(i), 1, 254)), volumes: at(i => lim(loud(i) * 255)), relative: at(() => true), ...(hiss.some(Boolean) ? {noiseFreq: hiss} : {})};
}
const fall = (len, power = 1) => i => Math.max(0, 1 - i / len) ** power, chord = (list, each) => i => list[Math.min(list.length - 1, Math.floor(i / each))] * 4;
export const littleFoxSounds = () => ({schema: 1, name: 'Little fox sounds', noiseTop: NOISE_TOP, voiceCount: 3, timingHz: HZ, patterns: [blankPattern('Nothing', 1, 3)], macros: [
  sound('Jump', 20, {tone: i => 4 + 30 * (i / 19) ** .7 * 1.6, duty: () => 64, loud: fall(21, .8)}),
  sound('Land', 12, {noise: i => 150 - i * 5, loud: fall(12, 1.6)}),
  sound('Step', 4, {noise: i => 176 - i * 12, loud: i => .4 * (1 - i / 4)}),
  sound('Yip', 15, {tone: i => i < 5 ? 40 + i * 9 : 76 - (i - 5) * 5.5, duty: i => 50 + i * 4, loud: i => Math.min(1, .5 + i / 6) * fall(15, .6)(i)}),
  sound('Pick up', 44, {tone: i => i < 9 ? 44 : 64, duty: () => 128, loud: i => i < 9 ? .8 : fall(36, 1.4)(i - 9)}),
  sound('Heart', 54, {tone: chord([12, 16, 19, 24], 8), duty: i => 128 - i % 8 * 3, loud: i => .85 * (i < 24 ? fall(13, .7)(i % 8) : fall(31, 1.5)(i - 24))}),
  sound('Twinkle', 60, {tone: chord([24, 31, 28, 36, 31, 36], 5), duty: () => 40, loud: i => (i < 25 ? fall(8, .8)(i % 5) * .7 : fall(36, 1.8)(i - 25) * .7)}),
  sound('Bell', 130, {tone: i => i < 2 ? 96 : 48, duty: i => 70 + 20 * Math.sin(i / 5), loud: i => .9 * Math.exp(-i / 34) * fall(130, .4)(i)}),
  sound('Pop', 7, {tone: i => i * 15, loud: fall(8, .6)}),
  sound('Blip', 5, {tone: () => 48, duty: () => 90, loud: fall(6, .7)}),
  sound('Whoosh', 48, {noise: i => 150 + 80 * Math.sin(i / 47 * Math.PI), loud: i => .7 * Math.sin((i + 1) / 49 * Math.PI) ** 1.5}),
  sound('Splash', 46, {noise: i => i < 4 ? 170 : 226 - i * .9, loud: i => i < 4 ? 1 : .75 * fall(42, 2)(i - 4)}),
  sound('Magic', 72, {tone: i => i * 1.35 + (i % 4 < 2 ? 0 : 28), duty: i => 40 + i, loud: i => .75 * Math.min(1, i / 6) * fall(73, .7)(i)}),
  sound('Oh no', 58, {tone: i => (i < 14 ? 0 : i < 28 ? -8 : -20 - (i - 28) * .5) + 3 * Math.sin(i * .9), duty: () => 90, loud: i => (i < 28 ? fall(18, .6)(i % 14) : fall(31, .9)(i - 28))}),
  sound('Thunder', 230, {noise: i => 110 - i * .16 + (i * 7919 % 13) * 2, duty: () => 200, loud: i => Math.min(1, i / 3) * fall(230, 1.6)(i) * (.75 + .25 * Math.sin(i * .21))}),
  // ---- the silly ones, for Peek! ----
  sound('Tip', 11, {tone: i => 48 + (i < 2 ? 14 - i * 7 : 0), duty: () => 70, loud: i => .9 * fall(11, 1.7)(i)}),
  sound('Toe', 13, {tone: i => 28 + (i < 2 ? 14 - i * 7 : 0), duty: () => 80, loud: i => .9 * fall(13, 1.7)(i)}),
  sound('Eep', 26, {tone: i => 62 + Math.min(i, 9) * 5 + (i > 9 ? 4 * Math.sin(i * 1.7) : 0), duty: () => 44, loud: i => Math.min(1, .4 + i / 5) * fall(27, .7)(i)}),
  sound('Hm', 30, {tone: i => (i < 11 ? 4 : 14 + (i - 11) * .9), duty: () => 150, loud: i => .8 * (i < 11 ? fall(13, .8)(i) : fall(20, .8)(i - 11))}),
  sound('Boing', 70, {tone: i => 18 + 40 * Math.sin(i * .5) * Math.exp(-i / 24) + i * .35, duty: i => 100 + 40 * Math.sin(i * .5), loud: fall(71, 1.1)}),
  sound('Plonk', 52, {tone: i => 44 - i * 9, noise: i => i < 7 ? 0 : 214 - i * .6, duty: () => 120, loud: i => i < 7 ? 1 : .8 * fall(46, 1.8)(i - 7)}),
  sound('Giggle', 58, {tone: i => [66, 58, 70, 60, 66, 54, 58][Math.min(6, i / 8 | 0)] + (i % 8 < 4 ? i % 8 * 4 : 12), duty: () => 56, loud: i => i % 8 < 6 ? (.95 - i / 90) * fall(7, .7)(i % 8) : 0}),
  sound('Achoo', 52, {tone: i => 30 + i * 9, noise: i => i < 6 ? 0 : 236 - (i - 6) * 1.4, duty: () => 90, loud: i => i < 6 ? .5 + i * .08 : fall(47, 1.3)(i - 6)}),
  sound('Clap', 10, {noise: i => 205 - i * 5, loud: i => i < 2 ? .7 : i < 3 ? .1 : fall(8, 1.5)(i - 3)}),
  sound('Rustle', 34, {noise: i => 222 + (i * 37 % 29) - 14, loud: i => .55 * Math.abs(Math.sin(i * .8)) * fall(35, .6)(i)}),
]});
