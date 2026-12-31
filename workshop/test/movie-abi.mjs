// Frozen draft v1.0 numeric contract, independent of Studio list order.
// Run directly, or via movie-roles.mjs (the existing CI entry point).
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import {ROLES} from '../../studio/movie-roles.mjs';
const root=new URL('../../',import.meta.url);
const lock=JSON.parse(fs.readFileSync(new URL('movie-abi-v1.json',import.meta.url),'utf8'));
const ctx=vm.createContext({});
for(const name of ['layers.js','story.js','pack.js'])
  vm.runInContext(fs.readFileSync(new URL('studio/'+name,root),'utf8'),ctx,{filename:name});
const plain=x=>JSON.parse(JSON.stringify(x));
const byId=(a,b)=>a[0]-b[0];
function snapshot(){
  return plain({
    schema:lock.schema,
    layers:ctx.DEMO_LAYERS.map(l=>[l.abi,l.id]).sort(byId),
    hooks:ctx.DEMO_HOOKS.map(h=>[h.abi,h.id,Object.keys(h.args)]).sort(byId),
    roles:ROLES.slice().sort(byId),
  });
}
function check(){
  assert.deepEqual(snapshot(),lock,'Draft v1.0 ABI changed; do not renumber, reuse, delete or silently extend IDs');
  for(const [id,name] of lock.layers) assert.equal(ctx.demoLayerNumber(name),id);
  for(const [id,name] of lock.hooks) assert.equal(ctx.demoHookNumber(name),id);
  assert.equal(ctx.demoLayerNumber('not-known'),-1);
  assert.equal(ctx.demoHookNumber('not-known'),-1);
}
check();
ctx.DEMO_LAYERS.reverse();
ctx.DEMO_HOOKS.reverse();
check();
const changed=ctx.DEMO_LAYERS[0]; const original=changed.abi;
changed.abi=1;assert.throws(check,/ABI changed/);changed.abi=original;
changed.id='changed-name';assert.throws(check,/ABI changed/);changed.id=lock.layers.find(([id])=>id===original)[1];
const h=ctx.DEMO_HOOKS[0];const orig=h.abi;h.abi=1;assert.throws(check,/ABI changed/);h.abi=orig;
check();
// Use the actual packing functions in their original lexical context.
const run=g=>{ctx.g=g;return plain(vm.runInContext('foxArgsOf(g,g.args)',ctx));};
const order=g=>{ctx.g=g;return plain(vm.runInContext('hookValueArgs(g)',ctx));};
const a={code:true,name:'sparkle',args:{kind:1,extra:7,x:64}};
const b={code:true,name:'sparkle',args:{extra:7,x:64,kind:1}};
assert.deepEqual(order(a),['kind','extra']);
assert.deepEqual(order(b),['kind','extra']);
assert.deepEqual(run(a),run(b),'known hook must not change wire slots on JSON reordering');
assert.deepEqual(run(b).slice(9,11),[1,7]);
ctx.g=a;const cArgs=vm.runInContext('foxArgs(g,g.args)',ctx);
ctx.g=b;assert.equal(vm.runInContext('foxArgs(g,g.args)',ctx),cArgs,'legacy C initializer uses the same hook slots');
const missing={code:true,name:'sparkle',args:{extra:7,x:64}};
assert.deepEqual(order(missing),['kind','extra']);
assert.deepEqual(run(missing).slice(9,11),[0,7],'missing kind must not let extras steal value[0]');
assert.deepEqual(order({...b,code:false}),['extra','kind'],'generic trigger order unchanged');
assert.deepEqual(order({...b,name:'other'}),['extra','kind'],'unknown hook order unchanged');
if(process.argv[2]){
  const header=fs.readFileSync(process.argv[2]+'/layers.h','utf8');
  const expected=[...lock.layers.map(([id,n])=>[n.toUpperCase().replace(/-/g,'_')+'_LAYER',id]),
                  ...lock.hooks.map(([id,n])=>[n.toUpperCase().replace(/-/g,'_')+'_HOOK',id])];
  const actual=[...header.matchAll(/\b([A-Z0-9_]+_(?:LAYER|HOOK))\s*=\s*(\d+)\b/g)].map(m=>[m[1],Number(m[2])]);
  assert.deepEqual(actual,expected,'generated C header must use explicit matching wire numbers');
}
console.log('  frozen v1 registry: 41 layers, 1 hook, 121 roles; reordered and mutation checks passed');
