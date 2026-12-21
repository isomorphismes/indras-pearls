// Reconstruct each browser mask from the baseline and its exact differing pixels.
// Refuse to use the reconstruction unless its raw RGBA SHA-256 matches the browser.
const fs = require('node:fs'), assert = require('node:assert/strict');
const hash = b => require('node:crypto').createHash('sha256').update(b).digest('hex');
const tsv = path => fs.readFileSync(path,'utf8').trim().split('\n').slice(1).map(s=>s.split('\t'));
const source = tsv('evidence/native.tsv'), diffs = tsv('evidence/differences.tsv');
const hashes = new Map(tsv('evidence/raw-sha256.tsv').map(r=>r.slice(0,2)));
const variants = ['000','001','100','101','010','011','110','111'].map(id=>tsv('build/trial-'+id+'.tsv'));
assert.deepEqual(source, variants[0]);
for(const rows of variants) assert.equal(rows.length,source.length);
console.log('id\tbaseline\tcenter\tdiv\tdiv_center\tsqrt\tsqrt_center\tdiv_sqrt\tdiv_sqrt_center');
for(const [i,r] of source.entries()){
  const [id,w,h]=r, n=w*h;
  const expected=Buffer.from(r[9],'hex');
  for(const [name,x,y] of diffs) if(name===id){
    const j=Number(y)*w+Number(x);
    expected[j>>3] ^= 1<<(j&7);
  }
  const rgba=Buffer.alloc(n*4,255);
  for(let j=0;j<n;j++) if(expected[j>>3] & (1<<(j&7))) rgba.fill(0,j*4,j*4+3);
  assert.equal(hash(rgba),hashes.get(id));
  const counts=variants.map(rows=>{
    assert.deepEqual(rows[i].slice(0,9),r.slice(0,9));
    const bits=Buffer.from(rows[i][9],'hex');
    assert.equal(bits.length,expected.length);
    let count=0;
    for(let j=0;j<n;j++) if((bits[j>>3]^expected[j>>3]) & (1<<(j&7))) count++;
    return count;
  });
  console.log([id,...counts].join('\t'));
}
