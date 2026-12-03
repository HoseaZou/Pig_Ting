// No dependencies: edit pig.json, run Node, then rebuild Arduino or desktop.
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const dir=path.dirname(fileURLToPath(import.meta.url));
const root=path.dirname(dir);
const assert=(ok,msg)=>{if(!ok) throw new Error(msg);};
const integer=(n,a,b)=>Number.isInteger(n)&&n>=a&&n<=b;
const quote=s=>JSON.stringify(s);
const str=(s,n,label)=>assert(typeof s==='string'&&s.length>0&&[...s].length<=n&&!/[\x00-\x1f]/.test(s),label);
function wavRead(file,rate) {
  const b=fs.readFileSync(file);
  assert(b.toString('ascii',0,4)==='RIFF'&&b.toString('ascii',8,12)==='WAVE','Expected RIFF WAV');
  let fmt,data;
  for(let p=12;p+8<=b.length;) {
    const n=b.readUInt32LE(p+4); assert(p+8+n<=b.length,'Truncated WAV chunk');
    const tag=b.toString('ascii',p,p+4);
    if(tag==='fmt ') fmt=b.subarray(p+8,p+8+n);
    if(tag==='data') data=b.subarray(p+8,p+8+n);
    p+=8+n+(n%2);
  }
  assert(fmt?.length>=16&&data,'WAV missing fmt/data');
  const channels=fmt.readUInt16LE(2), srcRate=fmt.readUInt32LE(4), bits=fmt.readUInt16LE(14);
  assert(fmt.readUInt16LE(0)===1&&[1,2].includes(channels)&&[8,16].includes(bits),'Use PCM 8/16-bit mono/stereo WAV');
  assert(srcRate>=8000&&srcRate<=96000,'WAV sample rate must be 8-96 kHz');
  const frames=Math.floor(data.length/(channels*bits/8));
  assert(frames>0&&frames/srcRate<=3,'WAV must contain 0-3 seconds');
  const source=Array.from({length:frames},(_,i)=>{
    let sum=0; for(let ch=0;ch<channels;ch++) {
      const offset=(i*channels+ch)*bits/8;
      sum+=bits===16 ? data.readInt16LE(offset)/32768 : (data[offset]-128)/128;
    } return sum/channels;
  });
  return Array.from({length:Math.floor(frames*rate/srcRate)},(_,i)=>{
    const pos=i*srcRate/rate, a=Math.floor(pos), f=pos-a;
    return source[Math.min(a,frames-1)]*(1-f)+source[Math.min(a+1,frames-1)]*f;
  });
}
function synth(c,rate) {
  assert(['snore','oink','talk'].includes(c.kind),'Unknown synth kind');
  assert(c.seconds>=0.15&&c.seconds<=3&&c.pitch>=60&&c.pitch<=500&&integer(c.seed,1,65535),'Invalid audio duration/pitch/seed');
  let seed=c.seed, phase=0, filtered=0;
  return Array.from({length:Math.round(c.seconds*rate)},(_,i)=>{
    const t=i/rate,u=t/c.seconds;
    seed=(Math.imul(seed,1664525)+1013904223)>>>0;
    const noise=seed/2147483648-1;
    filtered=filtered*0.85+noise*0.15;
    const syllables=c.kind==='talk'?4:c.kind==='oink'?2:1;
    const part=(u*syllables)%1;
    const envelope=Math.pow(Math.max(0,Math.sin(Math.PI*part)),1.8);
    const pitch=c.pitch*(c.kind==='snore' ? 0.9+0.18*Math.sin(u*6.28) : 1.3-0.55*part+0.05*Math.sin(41*t));
    phase+=2*Math.PI*pitch/rate;
    // Glottal harmonics, nasal formants, breath noise and slow snore rattling.
    let voice=0;
    for(let h=1;h<=12;h++) {
      const hz=pitch*h;
      const formant=Math.exp(-Math.pow((hz-650)/350,2))+0.5*Math.exp(-Math.pow((hz-1250)/450,2));
      voice+=Math.sin(phase*h)*(0.18/h+0.12*formant);
    }
    const breath=c.kind==='snore'?0.95:0.18;
    const rattle=c.kind==='snore' ? 0.65+0.35*Math.sin(2*Math.PI*27*t) : 1;
    return envelope*(voice*rattle+filtered*breath);
  });
}
function wav(samples,rate) {
  const b=Buffer.alloc(44+samples.length*2);
  b.write('RIFF'); b.writeUInt32LE(b.length-8,4); b.write('WAVEfmt ',8); b.writeUInt32LE(16,16);
  b.writeUInt16LE(1,20); b.writeUInt16LE(1,22); b.writeUInt32LE(rate,24); b.writeUInt32LE(rate*2,28);
  b.writeUInt16LE(2,32); b.writeUInt16LE(16,34); b.write('data',36); b.writeUInt32LE(samples.length*2,40);
  samples.forEach((v,i)=>b.writeInt16LE(v,44+i*2)); return b;
}
export function generate(config) {
  assert(config&&Array.isArray(config.dialogues)&&config.dialogues.length>=1&&config.dialogues.length<=128,'Need 1-128 dialogues');
  for(const [k,v] of Object.entries(config.profile||{})) {
    assert(['name','birthday','favorite','wish'].includes(k),'Unknown profile key '+k);
    str(v,['name','birthday'].includes(k)?6:12,'Invalid profile '+k);
  }
  for(const k of ['name','birthday','favorite','wish']) assert(config.profile?.[k],'Missing profile '+k);
  const texts=new Set();
  const dialogue=config.dialogues.map(d=>{
    str(d.text,48,'Invalid dialogue'); assert(integer(d.stage,0,4),'Dialogue stage must be 0-4');
    assert(Buffer.byteLength(d.text,'utf8')<96&&!texts.has(d.text),'Dialogue duplicated or too long'); texts.add(d.text);
    return `{${d.stage}, ${quote(d.text)}}`;
  });
  assert(config.dialogues.some(d=>d.stage===0),'Need at least one stage 0 dialogue');
  const slots=['head','outfit','necklace'], ids=new Set();
  assert(Array.isArray(config.wardrobe)&&config.wardrobe.length>=3&&config.wardrobe.length<=60,'Need 3-60 wardrobe items');
  const shapes=[],items=[];
  for(const item of config.wardrobe) {
    assert(integer(item.id,1,65535)&&!ids.has(item.id),'Wardrobe IDs must be unique 1-65535'); ids.add(item.id);
    const slot=slots.indexOf(item.slot); assert(slot>=0,'Unknown slot');
    str(item.name,8,'Item name must fit 8 characters');
    assert(integer(item.unlock_minutes,0,6000),'Invalid unlock minutes');
    assert(integer(item.x,-12,12)&&integer(item.y,-15,12),'Invalid sprite anchor');
    assert(Array.isArray(item.pixels)&&item.pixels.length>0&&item.pixels.length<=16,'Sprite height must be 1-16');
    const width=item.pixels[0].length; assert(width>0&&width<=24,'Sprite width must be 1-24');
    assert(item.x+width<=13&&item.y+item.pixels.length<=13,'Sprite exceeds pig bounds');
    const pixels=[];
    item.pixels.forEach((row,y)=>{
      assert(row.length===width,'Sprite rows must have equal width');
      for(let x=0;x<width;) {
        const ch=row[x]; let end=x+1; while(end<width&&row[end]===ch) end++;
        if(ch!=='.') {
          const hex=item.palette?.[ch]; assert(/^#[0-9a-fA-F]{6}$/.test(hex),'Missing/invalid palette color '+ch);
          const rgb=parseInt(hex.slice(1),16), c=(((rgb>>19)&31)<<11)|(((rgb>>10)&63)<<5)|((rgb>>3)&31);
          pixels.push(`{${item.x+x},${item.y+y},${end-x},1,${c}}`);
        } x=end;
      }
    });
    assert(pixels.length>0,'Sprite must not be empty');
    shapes.push(`static const CostumePixel COSTUME_${item.id}[] = {${pixels.join(',')}};`);
    items.push(`{${item.id},${slot},${item.unlock_minutes},${quote(item.name)},COSTUME_${item.id},${pixels.length}}`);
  }
  for(const slot of slots) assert(config.wardrobe.some(i=>i.slot===slot&&i.unlock_minutes===0),'Each slot needs a free item');
  const rate=config.audio?.sample_rate;
  assert(integer(rate,8000,22050),'Audio sample_rate must be 8000-22050');
  const required=['snore','oink_a','oink_b','talk_a','talk_b','talk_c'];
  assert(config.audio.clips?.length===required.length,'Exactly six named audio clips required');
  let sampleBytes=0; const previews=[],pcm=[];
  for(const id of required) {
    const c=config.audio.clips.find(c=>c.id===id); assert(c,'Missing audio '+id);
    assert(Number.isFinite(c.gain)&&c.gain>0&&c.gain<=0.85,'gain must be >0 and <=0.85');
    let raw;
    if(c.wav) {
      const file=path.resolve(dir,c.wav),rel=path.relative(dir,file);
      assert(!rel.startsWith('..')&&!path.isAbsolute(rel),'WAV must be inside customization folder');
      raw=wavRead(file,rate);
    } else raw=synth(c,rate);
    const peak=Math.max(0.001,...raw.map(Math.abs));
    const samples=raw.map((v,i)=>Math.round(v/peak*c.gain*32767*Math.min(1,i/(rate*0.008),(raw.length-1-i)/(rate*0.008))));
    sampleBytes+=samples.length*2;
    previews.push([id,wav(samples,rate)]);
    pcm.push(`static const int16_t AUDIO_${id}[] = {\n${Array.from({length:Math.ceil(samples.length/32)},(_,i)=>samples.slice(i*32,i*32+32).join(',')).join(',\n')}\n};`);
  }
  assert(sampleBytes<=320000,'Audio bank exceeds 320 KB');
  const header=`// Generated by customization/generate.mjs. Edit customization/pig.json instead.\n#pragma once\n#include <stdint.h>\n#include <stddef.h>\nstruct CustomLine { uint8_t stage; const char* text; };\nstatic const CustomLine CUSTOM_LINES[] = {${dialogue.join(',\n')}};\nstatic const size_t CUSTOM_LINE_COUNT=sizeof(CUSTOM_LINES)/sizeof(CUSTOM_LINES[0]);\n${Object.entries(config.profile).map(([k,v])=>`static const char* PROFILE_${k.toUpperCase()}=${quote(v)};`).join('\n')}\nstruct CostumePixel { int8_t x,y; uint8_t w,h; uint16_t color; };\nstruct CostumeItem { uint16_t id; uint8_t slot; uint16_t minutes; const char* name; const CostumePixel* pixels; uint16_t count; };\n${shapes.join('\n')}\nstatic const CostumeItem COSTUMES[]={${items.join(',\n')}};\nstatic const size_t COSTUME_COUNT=sizeof(COSTUMES)/sizeof(COSTUMES[0]);\n${pcm.join('\n')}\nstruct VoiceClip { const int16_t* data; size_t count; };\nstatic const uint32_t VOICE_RATE=${rate};\n${required.map(id=>`static const VoiceClip VOICE_${id}={AUDIO_${id},sizeof(AUDIO_${id})/sizeof(int16_t)};`).join('\n')}\n`;
  return {header,previews,sampleBytes};
}
function main() {
  const config=JSON.parse(fs.readFileSync(path.join(dir,'pig.json'),'utf8').replace(/^\uFEFF/,''));
  const result=generate(config); // Validate everything before writing any output.
  if(process.argv.includes('--check')) {
    assert(fs.readFileSync(path.join(root,'custom_assets.h'),'utf8')===result.header,'Generated header is stale; run generate.mjs');
    console.log('Customization valid and generated header up to date'); return;
  }
  fs.writeFileSync(path.join(root,'custom_assets.h'),result.header);
  fs.mkdirSync(path.join(dir,'preview'),{recursive:true});
  for(const [id,b] of result.previews) fs.writeFileSync(path.join(dir,'preview',id+'.wav'),b);
  console.log(`Generated ${config.wardrobe.length} costumes, ${config.dialogues.length} lines, ${result.sampleBytes} PCM bytes.`);
}
if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url)) {
  try {main();} catch(e) {console.error('Customization error: '+e.message); process.exitCode=1;}
}
