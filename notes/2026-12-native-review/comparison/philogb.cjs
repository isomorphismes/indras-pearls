// Inspect webpack's inline WGSL strings without executing application code.
// Pass the three unmodified main.*.bundle.js paths, in chronological order.
const fs=require('node:fs'),assert=require('node:assert/strict');
const sha=bytes=>require('node:crypto').createHash('sha256').update(bytes).digest('hex');
const expected=[
 ['23b79b95981a5103a3870f63ef2e0636dd0faf07','42d554d19cbddb5438cb932473045e4d475b8c9da8863413317de8cb70b7089d'],
 ['d29fb3ba2c7556b5e5de89507e0a33d01d88402e','721d9d0f7e87d437f2b58de43fa1736e8d9773403617ddb3cfa0c5f8f9242eb5'],
 ['a79569c45558de0f9313c3a8e70712c863931dbc','75184bcbdf8188534c4708d96a376b24aa3bdd98ca0dfdabf6408b2622a3782c']
];
assert.equal(process.argv.length,5);
console.log('deployment\tbundle_sha256\tmodule\tstage\tbytes\twgsl_sha256\tmaskit_line');
expected.forEach(([revision,digest],i)=>{
 const source=fs.readFileSync(process.argv[2+i],'utf8');
 assert.equal(sha(source),digest);
 const wgsl=[...source.matchAll(/\.createShaderModule\(\{code:("(?:[^"\\]|\\.)*")/g)].map(m=>JSON.parse(m[1]));
 assert.equal(wgsl.length,6);
 wgsl.forEach((s,j)=>{
  const name=s.match(/@(fragment|vertex|compute)\b/)[1];
  const line=s.split('\n').findIndex(l=>l.includes('fn maskit('))+1;
  console.log([revision,digest,j,name,Buffer.byteLength(s),sha(s),line||'-'].join('\t'));
 });
});
