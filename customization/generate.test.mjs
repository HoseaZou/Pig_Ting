import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {generate} from './generate.mjs';
const config=JSON.parse(fs.readFileSync(new URL('./pig.json',import.meta.url),'utf8'));
test('requested pig dialogues are unique, intact and available from stage zero',()=>{
  for(const text of ['不好好学习的人是臭猪！','好想在星露谷物语里酣畅淋漓地呆上一整天！','我既是猪，又是小狗，嘻嘻~']) {
    const matches=config.dialogues.filter(line=>line.text===text);
    assert.equal(matches.length,1);
    assert.equal(matches[0].stage,0);
    assert.ok(Buffer.byteLength(text,'utf8')<96);
  }
});
test('asset generation is deterministic; PCM is faded, bounded, and non-silent',()=>{
  const a=generate(config), b=generate(config);
  assert.equal(a.header,b.header);
  assert.ok(a.sampleBytes<320000);
  assert.equal(a.previews.length,6);
  for(const [,wav] of a.previews) {
    assert.equal(wav.toString('ascii',0,4),'RIFF');
    assert.equal(wav.readUInt16LE(22),1);
    assert.equal(wav.readUInt16LE(34),16);
    assert.equal(wav.readInt16LE(44),0);
    assert.equal(wav.readInt16LE(wav.length-2),0);
    let energy=0, peak=0;
    for(let p=44;p<wav.length;p+=2) {const s=wav.readInt16LE(p);energy+=s*s;peak=Math.max(peak,Math.abs(s));}
    assert.ok(energy>100000 && peak>500 && peak<=27853);
  }
});
test('bad customization fails before replacing generated assets',()=>{
  const variants=[
    c=>c.wardrobe[1].id=c.wardrobe[0].id,
    c=>c.wardrobe[0].pixels[0]='bad width',
    c=>c.wardrobe[0].palette.p='purple',
    c=>c.dialogues[0].stage=5,
    c=>c.dialogues.push(c.dialogues[0]),
    c=>c.audio.clips[0].gain=2,
    c=>c.audio.clips[0].seconds=100,
    c=>c.audio.clips[0].wav='../outside.wav',
    c=>c.profile.unknown='unsupported'
  ];
  for(const change of variants) {const c=structuredClone(config);change(c);assert.throws(()=>generate(c));}
});
test('a local WAV can replace a synthesized grunt',()=>{
  const c=structuredClone(config);
  c.audio.clips[1].wav='preview/oink_a.wav';
  const result=generate(c);
  assert.ok(result.previews.find(([name])=>name==='oink_a')[1].length>44);
});
test('all starter outfits cover sleeves and the full torso sides',()=>{
  const points=[[-8,3],[7,3],[-6,5],[5,5],[-6,7],[5,7]];
  for(const item of config.wardrobe.filter(i=>i.slot==='outfit')) {
    for(const [x,y] of points) {
      const pixel=item.pixels[y-item.y]?.[x-item.x];
      assert.ok(pixel && pixel!=='.',`${item.name}: exposed body at ${x},${y}`);
    }
  }
});
test('winter collection preserves legacy IDs and makes the Christmas set available at level one',()=>{
  const legacy={
    head:['草莓蝴蝶结','星光皇冠','薰衣草贝雷帽','草编农夫帽','牧场红头巾','雏菊小花环','星夜巫师帽','大绿蝴蝶结','圆圆老鼠耳'],
    outfit:['蓝莓背带裙','桃桃公主裙','薄荷小衬衫','农场背带装','牧场格子衫','花园小围裙','星夜巫师袍'],
    necklace:['许愿小星星','樱桃心心链','月光珍珠链','美人鱼吊坠','森林翡翠链','华丽宝石链','虚空幽灵坠','星之果实链']
  };
  for(const [slot,names] of Object.entries(legacy)) {
    const base={head:101,outfit:201,necklace:301}[slot];
    names.forEach((name,index)=>{
      const item=config.wardrobe.find(i=>i.id===base+index);
      assert.ok(item,`missing legacy ID ${base+index}`);
      assert.equal(item.slot,slot);
      assert.equal(item.name,name);
    });
  }
  for(const [id,slot,name,minutes] of [
    [110,'head','圣诞绒球帽',0],
    [111,'head','奶油绒线帽',5],
    [112,'head','冬日护耳帽',15],
    [208,'outfit','圣诞老人衣',0],
    [209,'outfit','羊羔绒冬衣',5],
    [210,'outfit','红格冬大衣',15]
  ]) {
    const item=config.wardrobe.find(i=>i.id===id);
    assert.ok(item,`missing winter ID ${id}`);
    assert.equal(item.slot,slot);
    assert.equal(item.name,name);
    assert.equal(item.unlock_minutes,minutes);
  }
});
test('winter clothes cover the arms and torso; winter hats stay fitted above the eyes',()=>{
  for(const id of [208,209,210]) {
    const item=config.wardrobe.find(i=>i.id===id);
    assert.equal(item.x,-9);
    assert.equal(item.y,1);
    assert.equal(item.pixels.length,9);
    assert.ok(item.pixels.every(row=>row.length===18));
    const covered=(x,y)=>{
      const pixel=item.pixels[y-item.y]?.[x-item.x];
      assert.ok(pixel && pixel!=='.',`${item.name}: exposed body at ${x},${y}`);
    };
    for(let y=2;y<=4;y++) for(const x of [-8,-7,6,7]) covered(x,y);
    for(let y=5;y<=9;y++) for(let x=-6;x<=5;x++) covered(x,y);
  }
  for(const id of [110,111,112]) {
    const item=config.wardrobe.find(i=>i.id===id);
    item.pixels.forEach((row,y)=>{
      [...row].forEach((pixel,x)=>{
        if(pixel==='.') return;
        assert.ok(item.y+y<=-5,`${item.name}: hides the eyes at ${item.x+x},${item.y+y}`);
        assert.ok(item.x+x>=-10 && item.x+x<=9,`${item.name}: extends beyond the fitted head width`);
      });
    });
  }
});
test('Santa costume retains red fabric, white fur trim and a dark gold-buckled belt',()=>{
  const coat=config.wardrobe.find(i=>i.id===208);
  assert.equal(coat.palette.r,'#C9474D');
  assert.equal(coat.palette.w,'#FFF4DD');
  assert.ok(coat.pixels[3].startsWith('www') && coat.pixels[3].endsWith('www'));
  assert.equal(coat.pixels[5],'..kkkkkgyygkkkkk..');
  assert.equal(coat.pixels.at(-1),'..wwwwwwwwwwwwww..');
  const hat=config.wardrobe.find(i=>i.id===110);
  assert.equal(hat.palette.r,coat.palette.r);
  assert.equal(hat.palette.w,coat.palette.w);
  assert.ok(hat.pixels[4].endsWith('ww..') && hat.pixels[5].endsWith('wwwl.'));
});
