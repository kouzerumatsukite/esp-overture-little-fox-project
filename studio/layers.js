// Fox studio: the layers of the demo that are drawn by code (overture/scenes.c). The leading integer is a permanent wire ID; studio/build.mjs
// writes layers.h from this list. `x y r o n mir` say what a field means for a layer; what is not named is not used.
'use strict';
var DEMO_LAYERS=[
 [0, 'heavens','Sun, moon and stars','Sky',{mir:'Makes half the room for a portrait'}],
 [1, 'gradient','Sky gradient','Sky',{x:['Light above',10],y:['Light below',40]}],
 [2, 'box','Plain light','Sky',{y:['From row',36],o:['Light %',24],far:0}],
 [3, 'dim','Darken all below','Light',{x:['What stays %',60]}],
 [4, 'flash','White flash','Light',{x:['White %',50]}],
 [5, 'glow','Glow','Light',{x:['Across',64],y:['Down',24],r:['Radius',20],o:['Light %',50],far:1}],
 [6, 'rays','Rays','Light',{x:['Across',64],y:['Down',24],r:['Turns',20],n:['How many',9],o:['Light %',15],mir:'Flares with the cymbal',far:1}],
 [7, 'ring','Ring for a note','Music',{x:['Across',64],y:['Down',24],n:['Voice, 16 = always',0],far:1}],
 [8, 'mist','Mist','Weather',{x:['Thick %',50]}],
 [9, 'twinkles','Twinkles','Sky',{y:['Rows',30],n:['How many',5],o:['Light %',80]}],
 [10, 'petals','Petals','Weather',{x:['Share %',100],n:['How many',10],mir:'Stay in the world while the camera moves',camera:true}],
 [11, 'theatre','Curtain','Stage',{x:['Open %',100],y:['Through it %',0]}],
 [12, 'confetti','Confetti','Weather',{n:['How many',26]}],
 [13, 'bursts','A burst for each cymbal','Music',{}],
 [14, 'moonlight','Moonlight on water','Light',{x:['Across',106],y:['Down',27],far:0}],
 [15, 'sea','Sea','Places',{x:['Across',0],y:['From row',25],o:['Light %',86],far:.35}],
 [16, 'asleep','Z z z','Foxes',{x:['Across',0],y:['Down',0],far:1}],
 [17, 'eyes','Eyes in the dark','Weather',{n:['How many',5]}],
 [18, 'paws','Paw prints with the plucked strings','Music',{}],
 [19, 'clarinet','The clarinet, close up','Music',{}],
 [20, 'voice-notes','Flying notes','Music',{x:['Across',64],y:['Down',30],r:['Drift',2],n:['Voice',0],far:1}],
 [21, 'night-ground','Night hills','Places',{x:['Across',0],y:['Down',24],o:['Light %',51],far:1}],
 [22, 'night-fox','Kouzy on four legs','Foxes',{x:['On the way',64],far:1}],
 [23, 'acts','Acts with the story','Foxes',{x:['Across',64],y:['Down',46],n:['0 Kouzy, 1 CutieDot',0],o:['Light %',100],far:1}],
 [24, 'hill','Both walk down the hill','Foxes',{x:['Down the hill',10],far:1}],
 [25, 'orchestra','The orchestra','Stage',{x:['Calm %',0],camera:true}],
 [26, 'stage-floor','Ground of the orchestra','Stage',{o:['Light %',59],camera:true}],
 [27, 'duo','The two in front','Foxes',{camera:true}],
 [28, 'world-light','World: day and night','World',{x:['Day %',100],y:['Night %',0],r:['Clearing opens %',0]}],
 [29, 'world-sky','World: far sky','World',{camera:true}],
 [30, 'world-hills','World: trees and mountains','World',{camera:true}],
 [31, 'world-gate','World: two old trees','World',{x:['Shut %',100],camera:true}],
 [32, 'world-ground','World: ground and things','World',{camera:true}],
 [33, 'world-shadow','World: somebody runs, too','World',{x:['Across',6],camera:true}],
 [34, 'world-kouzy','World: Kouzy on his way','World',{camera:true}],
 [35, 'world-cutiedot','World: CutieDot comes','World',{x:['Across',84],mir:'She is there and plays',camera:true}],
 [36, 'world-notes','World: flying notes','World',{x:['Across',24],y:['Down',24],r:['Drift',3],n:['Voice',2],mir:'Counted from Kouzy',camera:true}],
 [37, 'world-plants','World: plants close to us','World',{camera:true}],
 [38, 'world-lamp','World: light of his halo','World',{camera:true}],
 [39, 'fireflies','Fireflies','Weather',{y:['Centre row',25],r:['Spread in pixels',12],n:['How many (up to 24)',10],o:['Light %',85],mir:'Follow the forest'}],
 [40, 'concert','Woodland soloists and spotlights','Stage',{o:['Light %',90]}],
].map(([abi,id,name,who,is])=>({abi,id,name,who,is}));
// Triggers that the demo's code hears: a trigger of a scene with "The code hears it" and one of these names calls demo_hook() in overture/scenes.c
// from the moment it is fired, every picture. The leading integer is a permanent wire ID. `args` defines the order of hook-specific value slots.
var DEMO_HOOKS=[
 [0, 'sparkle','A star that twinkles once',{x:64,y:20,speed:100,visible:100,kind:0},'kind: 0 a star, 1 a glint'],
].map(([abi,id,name,args,hint])=>({abi,id,name,args,hint}));

// UI list order is not part of the movie/firmware ABI.
var demoLayerNumber = id => DEMO_LAYERS.find(l=>l.id===id)?.abi ?? -1;
var demoHookNumber = id => DEMO_HOOKS.find(h=>h.id===id)?.abi ?? -1;
