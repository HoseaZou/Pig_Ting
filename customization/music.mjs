// Dependency-free, monophonic MIDI/JSON -> compact firmware score.
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const dir=path.dirname(fileURLToPath(import.meta.url));
const check=(ok,msg)=>{if(!ok) throw Error(msg);};
export function readMidi(b) {
  check(b.length>=14&&b.toString('ascii',0,4)==='MThd','Invalid MIDI header');
  const headerSize=b.readUInt32BE(4),format=b.readUInt16BE(8),count=b.readUInt16BE(10),division=b.readUInt16BE(12);
  check(headerSize>=6&&format<=1&&count>0&&count<=128&&division>0&&!(division&0x8000),'Use format 0/1 PPQN MIDI');
  const tracks=[],tempos=[{tick:0,us:500000}];let p=8+headerSize;
  for(let ti=0;ti<count;ti++) {
    check(p+8<=b.length&&b.toString('ascii',p,p+4)==='MTrk','Missing MIDI track');
    let end=p+8+b.readUInt32BE(p+4);p+=8;check(end<=b.length,'Truncated MIDI track');
    let tick=0,running=0,name='',notes=[],active=new Map();
    const byte=()=>{check(p<end,'Truncated MIDI event');return b[p++];};
    const vlq=()=>{let n=0;for(let i=0;i<4;i++){let v=byte();n=n*128+(v&127);if(!(v&128)) return n;}throw Error('Invalid MIDI VLQ');};
    while(p<end) {
      tick+=vlq();check(tick<=0x7fffffff,'MIDI duration too long');
      let status=byte();
      if(status<128){check(running>=128,'Invalid MIDI running status');p--;status=running;}
      else if(status<240) running=status;
      if(status===255) {
        const type=byte(),n=vlq();check(p+n<=end,'Truncated MIDI meta event');
        if(type===81) {check(n===3,'Invalid MIDI tempo');const us=b.readUIntBE(p,3);check(us>0,'Zero MIDI tempo');tempos.push({tick,us});}
        if(type===3) name=b.toString('utf8',p,p+n);
        p+=n;running=0;
      } else if(status===240||status===247) {
        const n=vlq();check(p+n<=end,'Truncated MIDI SysEx');p+=n;running=0;
      } else {
        check(status>=128&&status<240,'Unsupported MIDI event');
        const kind=status>>4,channel=status&15,a=byte(),v=(kind===12||kind===13)?0:byte();
        check(a<128&&v<128,'Invalid MIDI data byte');
        const key=channel*128+a;
        if(kind===9&&v>0) {check(!active.has(key),'Repeated note-on without note-off');active.set(key,{pitch:a,start:tick,channel});}
        else if(kind===8||(kind===9&&v===0)) {
          const note=active.get(key);
          if(note) {if(tick>note.start) notes.push({...note,end:tick});active.delete(key);}
        }
      }
    }
    check(active.size===0,'MIDI has notes without note-off');tracks.push({name,notes});
  }
  tempos.sort((a,b)=>a.tick-b.tick);
  return {division,tempos,tracks};
}
export function midiMelody(midi,track,channel) {
  check(Number.isInteger(track)&&midi.tracks[track],'Set a valid zero-based MIDI track');
  check(channel===undefined||(Number.isInteger(channel)&&channel>=0&&channel<=15),'Channel must be 0-15');
  const notes=midi.tracks[track].notes.filter(n=>channel===undefined||n.channel===channel).sort((a,b)=>a.start-b.start);
  check(notes.length>0,'Selected track/channel has no notes');
  const ms=tick=>{
    let result=0,prev=0,us=500000;
    for(const t of midi.tempos) {if(t.tick>tick) break;result+=(t.tick-prev)*us/midi.division/1000;prev=t.tick;us=t.us;}
    return Math.round(result+(tick-prev)*us/midi.division/1000);
  };
  let endTick=0,endMs=0;const result=[];
  const append=(pitch,duration)=>{while(duration>0){const part=Math.min(60000,duration);result.push([pitch,part]);duration-=part;}};
  for(const n of notes) {
    check(n.start>=endTick,'Polyphonic track: select a single melody track/channel (no overlapping notes)');
    const start=ms(n.start),end=ms(n.end);
    if(start>endMs) append(0,start-endMs);
    check(n.pitch>=21&&n.pitch<=108,'Melody pitch must be MIDI 21-108');
    if(end>start) append(n.pitch,end-start);
    endTick=n.end;endMs=end;
  }
  return result;
}
export function generateMusic(config,base=dir) {
  check(Array.isArray(config.songs)&&config.songs.length>=1&&config.songs.length<=24,'Use 1-24 songs');
  let ids=new Set(),arrays=[],entries=[],total=0;
  for(const s of config.songs) {
    check(typeof s.id==='string'&&/^[a-z][a-z0-9_]{0,31}$/.test(s.id)&&!ids.has(s.id),'Invalid/duplicate song id');ids.add(s.id);
    for(const key of ['title','artist']) check(typeof s[key]==='string'&&s[key].length>0&&[...s[key]].length<=14&&!/[\x00-\x1f]/.test(s[key]),'Song '+key+' must have 1-14 characters');
    let notes=s.notes;
    if(s.midi) {
      check(!notes?.length,'Use notes OR midi, not both');
      const file=path.resolve(base,s.midi),rel=path.relative(base,file);
      check(!rel.startsWith('..')&&!path.isAbsolute(rel),'MIDI must be inside customization');
      check(fs.statSync(file).size<=4000000,'MIDI exceeds 4 MB');
      notes=midiMelody(readMidi(fs.readFileSync(file)),s.track,s.channel);
    }
    check(Array.isArray(notes)&&notes.length<=4000,'Use up to 4000 notes per song');
    let duration=0;
    const data=notes.map(n=>{
      check(Array.isArray(n)&&n.length===2&&Number.isInteger(n[0])&&(n[0]===0||(n[0]>=21&&n[0]<=108))&&Number.isInteger(n[1])&&n[1]>=1&&n[1]<=60000,'Notes use [MIDI pitch 21-108 or 0 rest, duration 1-60000 ms]');
      duration+=n[1];return `{${n[0]===0?0:Math.round(440*2**((n[0]-69)/12))},${n[1]}}`;
    });
    check(duration<=1200000,'Song exceeds 20 minutes');total+=data.length;check(total<=16000,'Song bank exceeds 16000 notes');
    if(data.length) arrays.push(`static const MusicNote NOTES_${s.id}[]={${data.join(',')}};`);
    entries.push(`{${JSON.stringify(s.title)},${JSON.stringify(s.artist)},${data.length?'NOTES_'+s.id:'nullptr'},${data.length},${duration}}`);
  }
  return `// Generated by customization/music.mjs; edit songs.json.\n#pragma once\n#include <stdint.h>\nstruct MusicNote { uint16_t hz,ms; };\nstruct PigSong { const char* title; const char* artist; const MusicNote* notes; uint16_t count; uint32_t duration; };\n${arrays.join('\n')}\nstatic const PigSong PIG_SONGS[]={${entries.join(',\n')}};\nstatic const int PIG_SONG_COUNT=sizeof(PIG_SONGS)/sizeof(PIG_SONGS[0]);\n`;
}
if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url)) {
  try {
    if(process.argv[2]==='--inspect') {
      const file=path.resolve(process.argv[3]||'');check(fs.statSync(file).size<=4000000,'MIDI exceeds 4 MB');
      const m=readMidi(fs.readFileSync(file));
      console.table(m.tracks.map((t,i)=>({track:i,name:t.name,notes:t.notes.length,channels:[...new Set(t.notes.map(n=>n.channel))].join(',')})));
    } else {
      const header=generateMusic(JSON.parse(fs.readFileSync(path.join(dir,'songs.json'),'utf8'))),file=path.join(dir,'..','music_assets.h');
      if(process.argv.includes('--check')) check(fs.readFileSync(file,'utf8')===header,'Music header stale; run music.mjs');
      else fs.writeFileSync(file,header);
      console.log('Music scores validated. Original melodies are ready to play.');
    }
  } catch(e) {console.error('Music error: '+e.message);process.exitCode=1;}
}
