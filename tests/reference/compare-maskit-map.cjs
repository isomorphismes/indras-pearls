'use strict';

// Supply replay-maskit.cjs --all output and the ICK-built maskit-scene test.
const assert = require('node:assert/strict');
const { createHash } = require('node:crypto');
const { readFileSync } = require('node:fs');
const { spawnSync } = require('node:child_process');
const { resolve } = require('node:path');
const expected = require('./maskit.json');

assert.equal(process.argv.length, 4,
    'Usage: node compare-maskit.cjs SWEEP_ALL_JSONL NATIVE_TEST');
const grid = readFileSync(process.argv[2]);
assert.equal(createHash('sha256').update(grid).digest('hex'), expected.gridSweepSha256);
const records = grid.toString('utf8').trimEnd().split('\n');
assert.equal(records.length, 201);
const input = records.map((line, tick) => {
    const { stop, p, q, mu, bbox, w, h, probes } = JSON.parse(line);
    assert.equal(stop, tick / 100);
    const header = [tick, p, q, ...mu, w, h, bbox.minX, bbox.maxX, bbox.minY, bbox.maxY, probes.length];
    return [header, ...probes].map(row => row.join(' ')).join('\n');
}).join('\n');
const run = spawnSync(resolve(process.argv[3]), ['--compare-grid'],
    { input, stdio: ['pipe', 'inherit', 'inherit'] });
if (run.error) throw run.error;
assert.equal(run.status, 0, 'Native classifier comparison failed');
