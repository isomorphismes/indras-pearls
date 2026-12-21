// Run the original page (including its own click handler) with four local, pinned assets.
// Node + Playwright. The only browser traffic permitted is fulfilled from upstream/.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {createHash} = require('node:crypto');
const {chromium} = require('playwright');
const file = name => path.join(__dirname, name);
const hash = b => createHash('sha256').update(b).digest('hex');
const base = 'https://dgulotta.github.io/kleinian/';
const which = process.argv[3] || 'evidence/native.tsv';
const work = file('build/results');
const write = (name, data) => fs.writeFileSync(path.join(work,name), data);
const read = name => fs.readFileSync(file(name));
;

function pixels(hex,n) {
  assert.equal(hex.length,2*Math.ceil(n/8));
  assert.match(hex,/^[0-9a-f]+$/);
  const bits=Buffer.from(hex,'hex'), out=Buffer.alloc(n*4,255);
  for(let i=0;i<n;i++) if ((bits[i>>3]>>(i&7))&1) out.fill(0,i*4,i*4+3);
  return out;
}
function rowOrder(image,w,h){
  const row=Buffer.alloc(image.length);
  for(let x=0;x<w;x++) for(let y=0;y<h;y++)
    row.writeUInt32LE(image.readUInt32LE((x*h+y)*4),(y*w+x)*4);
  return row;
}
function diff(a,b,w,h,crop=false,flip=false){
  assert.equal(a.length,w*h*4); assert.equal(b.length,a.length);
  const margin=crop ? h/4 : 0;
  let count=0;
  for(let y=margin;y<h-margin;y++) for(let x=0;x<w;x++){
    const i=(y*w+x)*4, j=((flip?h-1-y:y)*w+x)*4;
    if(a.readUInt32LE(i)!==b.readUInt32LE(j)) count++;
  }
  return count;
}
async function main(){
  fs.mkdirSync(work,{recursive:true});
  for(const line of read('inputs.sha256').toString().trim().split('\n')){
    const [digest,name]=line.split('  '); assert.equal(hash(read(name)),digest,name);
  }
  const native=read(which);
  assert.equal(hash(native),hash(read('evidence/native.tsv')),'native output changed');
  const cases=native.toString().trim().split('\n').slice(1);
  assert.equal(cases.length,13);
  const browser=await chromium.launch({executablePath:process.argv[2],args:['--disable-gpu']});
  try {
    const page=await browser.newPage({viewport:{width:1080,height:1120},deviceScaleFactor:1});
    const errors=[];
    page.on('pageerror', e=>errors.push(e.message));
    await page.route('**/*', r=>{
      const u=r.request().url(), f=u.slice(base.length);
      return u.startsWith(base) && ['index.html','index.js','kleinian_web.js','kleinian_web_bg.wasm'].includes(f)
        ? r.fulfill({path:file('upstream/'+f)}) : r.abort();
    });
    await page.goto(base+'index.html');
    await page.waitForFunction(()=>performance.getEntriesByType('resource').some(r=>r.name.endsWith('.wasm')));
    // Wait until asynchronous wasm-bindgen initialization has attached the real handler.
    await page.fill('#width','3'); await page.fill('#height','2'); await page.fill('#iters','4');
    await page.waitForFunction(()=>{document.getElementById('render').click();return document.querySelector('canvas').width===3;});
    // Decode lossless PNGs back to RGBA with no interpolation or dimension changes.
    const decode=async (png,w,h)=>Buffer.from(await page.evaluate(async ([src,w,h])=>{
      const img=new Image(); img.src='data:image/png;base64,'+src; await img.decode();
      if(img.naturalWidth!==w||img.naturalHeight!==h) throw Error('wrong capture size');
      const c=document.createElement('canvas'); c.width=w; c.height=h;
      const ctx=c.getContext('2d'); ctx.drawImage(img,0,0);
      const data=ctx.getImageData(0,0,w,h).data, parts=[];
      for(let i=0;i<data.length;i+=8192) parts.push(String.fromCharCode(...data.subarray(i,i+8192)));
      return btoa(parts.join(''));
    },[png.toString('base64'),w,h]),'base64');
    const png=async (rgba,w,h)=>Buffer.from(await page.evaluate(([raw,w,h])=>{
      const c=document.createElement('canvas'); c.width=w; c.height=h;
      c.getContext('2d').putImageData(new ImageData(Uint8ClampedArray.from(atob(raw),v=>v.charCodeAt(0)),w,h),0,0);
      return c.toDataURL().split(',')[1];
    },[rgba.toString('base64'),w,h]),'base64');
    const rows=['case\tw\th\trequest\tpoints\twasm_black\tc_black\twasm_vs_c\tc_vs_row\twasm_reordered_vs_row\tcanvas_vs_screenshot\tnov05_vs_c\tnov05_vs_row\tnov10_vs_c\tnov10_vs_row\tnov10_vs_yflip'];
    const hashes=['case\twasm_rgba\thistorical_rgba\trow_rgba'];
    const deltas=['case\traw_x\traw_y\tcorrect_x\tcorrect_y\twasm_red\tc_red'];
    for(const line of cases){
      const [id,sw,sh,request,points,ar,ai,br,bi,oldHex,rowHex]=line.split('\t');
      const w=+sw,h=+sh;
      const old=pixels(oldHex,w*h), row=pixels(rowHex,w*h);
      assert(rowOrder(old,w,h).equals(row),'C layout permutation');
      assert(diff(old,row,w,h)>0,'layout mutant survived');
      await page.evaluate(values=>{for(const [k,v] of Object.entries(values)) document.getElementById(k).value=v;},
        {width:sw,height:sh,'a-re':ar,'a-im':ai,'b-re':br,'b-im':bi,type:'oi',iters:request});
      await page.click('#render');
      assert.deepEqual(errors,[]);
      const raw=Buffer.from(await page.evaluate(()=>{
        const c=document.getElementById('drawing'),ctx=c.getContext('2d');
        const bytes=ctx.getImageData(0,0,c.width,c.height).data, parts=[];
        for(let i=0;i<bytes.length;i+=8192) parts.push(String.fromCharCode(...bytes.subarray(i,i+8192)));
        return btoa(parts.join(''));
      }),'base64');
      const shot=await page.locator('#drawing').screenshot();
      const display=await decode(shot,w,h);
      const drawError=diff(raw,display,w,h); assert.equal(drawError,0,'canvas vs screenshot');
      let wb=0, cb=0;
      for(let i=0;i<w*h;i++){
        const a=raw.readUInt32LE(4*i), b=old.readUInt32LE(4*i);
        assert(a===0xff000000 || a===0xffffffff);
        if(a===0xff000000) wb++; if(b===0xff000000) cb++;
        if(a!==b) deltas.push([id,i%w,Math.floor(i/w),Math.floor(i/h),i%h,raw[4*i],old[4*i]].join('\t'));
      }
      const err=diff(raw,old,w,h), re=diff(rowOrder(raw,w,h),row,w,h);
      assert.equal(err,re); assert(wb>0 && wb<w*h);
      write(id+'-wasm.png',shot); write(id+'-c.png',await png(old,w,h)); write(id+'-row.png',await png(row,w,h));
      let screen=Array(5).fill('NA');
      if(w===320 && h===640){
        const before=await decode(read('captures/old-'+id+'.png'),w,h);
        const after=await decode(read('captures/new-'+id+'.png'),w,h);
        screen=[diff(before,old,w,h,true),diff(before,row,w,h,true),diff(after,old,w,h,true),
          diff(after,row,w,h,true),diff(after,row,w,h,true,true)];
        assert(screen[0]===0 && screen[3]===0 && screen[1]>0 && screen[2]>0,'wrong display layout');
        if(id!=='default') assert(screen[4]>0,'Y flip survived an asymmetric case');
      }
      rows.push([id,w,h,request,points,wb,cb,err,diff(old,row,w,h),re,drawError,...screen].join('\t'));
      hashes.push([id,hash(raw),hash(old),hash(row)].join('\t'));
    }
    assert.deepEqual(errors,[]);
    for(const [name,lines] of [['results',rows],['raw-sha256',hashes],['differences',deltas]]){
      const value=lines.join('\n')+'\n'; write(name+'.tsv',value);
      if(fs.existsSync(file('evidence/'+name+'.tsv'))) assert.equal(value,read('evidence/'+name+'.tsv').toString(),name);
    }
    console.log(browser.version(),rows.join('\n'));
  } finally { await browser.close(); }
}
main().catch(e=>{console.error(e);process.exitCode=1;});
