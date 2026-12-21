// Assemble one offline HTML file from verified captures, actual C masks and upstream wasm-bindgen.
const fs=require('node:fs'),path=require('node:path');
const read=f=>fs.readFileSync(path.join(__dirname,f));
const table=f=>read('evidence/'+f+'.tsv').toString().trim().split('\n').slice(1).map(row=>row.split('\t'));
const png=f=>read(f+'.png').toString('base64');
const cases=table('results').map(([id,w,h,request,n,wb,cb,err,changes,perm,draw,l,wrong,bad,r,flip],i)=>{
 const line=table('native')[i];
 if(line[0]!==id||draw!=='0'||perm!==err)throw Error('inconsistent evidence');
 const imgs=['c','row'].map(tag=>png('build/results/'+id+'-'+tag));
 const expect=[+err,+changes];
 if(l!=='NA'){
  imgs.push(...['old','new'].map(tag=>png('captures/'+tag+'-'+id)));
  expect.push(+l,+r,+bad,+flip);
 }
 return {id,w:+w,h:+h,request:+request,n:+n,tr:line.slice(5,9).map(Number),imgs,expect};
});
const replacements={MIT:read('upstream/LICENSE-MIT').toString(),GLUE:read('upstream/kleinian_web.js').toString(),
 CASES:JSON.stringify(cases),WASM:read('upstream/kleinian_web_bg.wasm').toString('base64')};
const html=read('viewer.in.html').toString().replace(/@@([A-Z]+)@@/g,(_,k)=>replacements[k]);
fs.writeFileSync(path.join(__dirname,'build/Indra-pixels.html'),html);
