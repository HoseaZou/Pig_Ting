import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {generateMusic,readMidi,midiMelody} from './music.mjs';
const config=JSON.parse(fs.readFileSync(new URL('./songs.json',import.meta.url),'utf8'));
function vlq(n) {const out=[n&127];while(n>>=7)out.unshift((n&127)|128);return out;}
function track(events) {
  const data=Buffer.from(events.flat().concat([0,255,47,0]));
  const h=Buffer.alloc(8);h.write('MTrk');h.writeUInt32BE(data.length,4);return Buffer.concat([h,data]);
}
function midi(tracks) {
  const h=Buffer.alloc(14);h.write('MThd');h.writeUInt32BE(6,4);h.writeUInt16BE(tracks.length>1?1:0,8);h.writeUInt16BE(tracks.length,10);h.writeUInt16BE(480,12);return Buffer.concat([h,...tracks]);
}
test('the three requested slots now contain original melodies',()=>{
  const out=generateMusic(config);
  assert.equal(out,generateMusic(config));
  for(const id of ['flower_dance','mohe','dreamland']) {
    assert.match(out,new RegExp(`NOTES_${id}`));
    assert.ok(config.songs.find(s=>s.id===id).notes.length>=24);
  }
  assert.match(out,/NOTES_star_candy/);
  assert.ok(config.songs.find(s=>s.id==='star_candy').notes.reduce((sum,n)=>sum+n[1],0)>=30000);
});
test('format 1 MIDI respects global tempo, rests, and selected melody track',()=>{
  const b=midi([
    track([[0,255,81,3,7,161,32],[...vlq(240),255,81,3,3,208,144]]),
    track([[0,144,60,90],[...vlq(240),128,60,0],[...vlq(240),144,64,90],[...vlq(480),128,64,0]])
  ]);
  assert.deepEqual(midiMelody(readMidi(b),1),[[60,250],[0,125],[64,250]]);
});
test('running status and velocity-zero note-off work; overlaps are not silently rewritten',()=>{
  const b=midi([track([[0,144,60,100],[...vlq(480),60,0],[0,64,100],[...vlq(240),64,0]])]);
  assert.deepEqual(midiMelody(readMidi(b),0),[[60,500],[64,250]]);
  const chord=midi([track([[0,144,60,90],[0,145,64,90],[...vlq(480),128,60,0],[0,129,64,0]])]);
  const parsed=readMidi(chord);
  assert.throws(()=>midiMelody(parsed,0),/Polyphonic/);
  assert.deepEqual(midiMelody(parsed,0,1),[[64,500]]);
});
test('bad scores and truncated MIDI are rejected',()=>{
  const changes=[
    c=>c.songs[1].id=c.songs[0].id,
    c=>c.songs[0].notes=[[140,100]],
    c=>c.songs[0].notes=[[60,0]],
    c=>c.songs[0].notes=[[60,Infinity]],
    c=>c.songs[0].midi='../outside.mid',
    c=>c.songs[0].notes=Array.from({length:21},()=>[60,60000]),
    c=>c.songs[0].title='x'.repeat(15)
  ];
  for(const change of changes) {const c=structuredClone(config);change(c);assert.throws(()=>generateMusic(c));}
  assert.throws(()=>readMidi(Buffer.from('MThd')));
  const b=midi([track([[0,144,60,100],[...vlq(480),128,60,0]])]);
  for(let n=0;n<b.length;n++) assert.throws(()=>readMidi(b.subarray(0,n)));
  const dangling=midi([track([[0,144,60,100]])]);assert.throws(()=>readMidi(dangling));
});
