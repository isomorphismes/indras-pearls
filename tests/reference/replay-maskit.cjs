'use strict';

// Host-side reference only. Supply both files from one pinned upstream
// deployment. Nothing from the web bundle is linked into Android.
const assert = require('node:assert/strict');
const { createHash } = require('node:crypto');
const { readFileSync, writeFileSync } = require('node:fs');
const { join } = require('node:path');
const vm = require('node:vm');
const { createCanvas } = require('@napi-rs/canvas');
const reference = require('./maskit.json');
const sha256 = data => createHash('sha256').update(data).digest('hex');

function checkedInputs(runtimePath, bundlePath) {
    const runtime = readFileSync(runtimePath);
    const bundle = readFileSync(bundlePath);
    assert.equal(sha256(runtime), '14127482d4d4513091de37b442863334085c8077370e2b87ea0e06b880e1bf00',
        'Wrong deployment runtime');
    const digest = sha256(bundle);
    const article = digest === '721d9d0f7e87d437f2b58de43fa1736e8d9773403617ddb3cfa0c5f8f9242eb5';
    assert(article || digest === '75184bcbdf8188534c4708d96a376b24aa3bdd98ca0dfdabf6408b2622a3782c',
        'Wrong deployment main bundle');
    return { runtime, bundle, digest, article };
}

// The upstream input listener sees a numeric range value. Hidden controls
// supply the initial numerator, denominator and cusp flag from index.html.
function element(id) {
    const initial = { denominator: 15, numerator: 2, trace: 2, 'µ_im': 2 };
    return {
        value: initial[id] || 0,
        get valueAsNumber() { return Number(this.value); },
        checked: id === 'cusp',
        style: {},
        addEventListener(name, callback) { this[name] = callback; },
        setAttribute() {}, appendChild() {}, querySelector: element
    };
}

function observeHost({ runtime, bundle, article }) {
    const document = {
        body: element(), getElementById: element, querySelector: element,
        createElementNS: element,
        createElement: name => name === 'canvas' ? createCanvas(1, 1) : element()
    };
    const scope = { document, console, navigator: {}, window: {}, requestAnimationFrame() {} };
    scope.self = scope;
    const context = vm.createContext(scope);
    const run = source => vm.runInContext(source, context, { timeout: 15000 });
    run(runtime.toString());
    // Stop immediately before the web entry point. Expose the existing
    // controls, renderer prototype and upload destination for inspection.
    const entry = article ? 'My(target,0,0,cy,uy)' : 'Oy(document.body,target,0,0,cy,uy)';
    const source = bundle.toString();
    const marker = 'en(Gh,{});var ';
    assert.equal(source.split(marker).length, 2);
    run(source.replace(marker, 'en(Gh,{});self.inspectHost={gpu:h,prototype:Xh.prototype,start:target=>' +
        entry + '};return;var '));

    const host = scope.inspectHost;
    const uniforms = new Float32Array(88);
    let packet, canvas, bounds, callCount = 0, buildClassifier = true;
    // Capture original uniform writes and the canvas offered to the GPU.
    host.gpu.device = { queue: { copyExternalImageToTexture(input) { canvas = input.source; } } };
    const target = Object.assign(Object.create(host.prototype), {
        circlesUniformsBuffer: { setSubData(offset, values) { uniforms.set(values, offset / 4); } },
        createTextureCanvas() { return {}; },
        createTextureCanvasBindGroup() {},
        setLimitSetCusped(p, q, mu, ...extra) {
            packet = { fraction: [p, q], mu: [mu.re, mu.im] };
            ++callCount;
            if (buildClassifier) host.prototype.setLimitSetCusped.call(this, p, q, mu, ...extra);
        }
    });
    Object.defineProperty(target, 'bbox', {
        set(value) {
            bounds = value;
            assert(Reflect.set(host.prototype, 'bbox', value, target));
        }
    });
    const controls = host.start(target).maskitSliceControls;
    assert.equal(callCount, 1);
    return function sample(slider, classifier) {
        buildClassifier = classifier;
        if (slider !== null) {
            canvas = undefined;
            const before = callCount;
            controls.inputRe.value = slider;
            controls.inputRe.input();
            assert.equal(callCount, before + 1, 'Slider did not rebuild the group once');
        }
        if (!classifier) return packet;
        const { width, height } = canvas;
        const pixels = canvas.getContext('2d').getImageData(0, 0, width, height).data;
        return { ...packet, width, height, pixels, bounds,
            uniforms: Array.from(uniforms, v => v === 0 ? 0 : v) };
    };
}

function checkHost(expected, actual) {
    const { pixels, width, height, uniforms } = actual;
    assert.deepEqual(actual.fraction, expected.fraction);
    assert.deepEqual(actual.mu, expected.mu);
    assert.deepEqual([width, height], expected.size);
    const [re, im] = expected.mu.map(Math.fround);
    const traceImaginary = re === 0 ? 0 : -re;
    assert.deepEqual(uniforms.slice(16, 34), [
        im, 0, 0, 0, traceImaginary, -1, -1, 0,  // a
        1, 2, 0, 1, 0, 0, 0, 0,                 // b
        im, traceImaginary
    ]);
    assert.deepEqual(uniforms.slice(64, 68), expected.bounds);
    assert.deepEqual(uniforms.slice(72, 84), [2, 1, 0, 0, 6, 0, 1, 1, 6, 1, 1, 1]);
    for (const [column, row, ...rgba] of expected.texels) {
        const offset = 4 * (row * width + column);
        assert.deepEqual(Array.from(pixels.subarray(offset, offset + 4)), rgba,
            'Wrong classifier texel at ' + column + ',' + row);
    }
    assert.equal(sha256(pixels), expected.classifierSha256, 'Canvas classifier drift');
}

// Independent mathematical replay. Require the entire bilinear footprint
// to be constant so no choice of interpolation rounding decides a test.
function checkOrbits(expected, actual, shiftDirection = 1) {
    const [real, imaginary] = actual.mu;
    const { width, height, pixels } = actual;
    const close = (left, right) => assert(Math.abs(left - right) <= 1e-12, left + ' differs from ' + right);
    for (const orbit of expected.orbits) {
        let [x, y] = orbit.start;
        for (const [wrapped, shift, generator, nextX, nextY] of orbit.steps) {
            assert(y >= 0 && y <= imaginary, 'Fixture continued after escape');
            x -= 2 * Math.floor((x - real * y / imaginary + 1) / 2);
            close(x, wrapped);
            const column = Math.floor(width * (x + 1) / (real + 2) - 0.5);
            const row = Math.floor(height * y / imaginary - 0.5);
            assert(column >= 0 && column + 1 < width && row >= 0 && row + 1 < height);
            const offset = 4 * (row * width + column);
            const rgba = pixels.subarray(offset, offset + 4);
            for (const neighbor of [offset + 4, offset + width * 4, offset + width * 4 + 4])
                assert.deepEqual(pixels.subarray(neighbor, neighbor + 4), rgba, 'Probe touches an edge');
            const displacement = shiftDirection * 2 * (Number(rgba[1] > 0) - Number(rgba[2] > 0));
            assert(displacement === shift, 'Wrong horizontal shift');
            x += displacement;
            const inverse = rgba[0] > 0;
            assert.equal(inverse ? 'inverse' : 'forward', generator);
            if (inverse) { x -= real; y -= imaginary; }
            const normSquared = x * x + y * y;
            x = x / normSquared + (inverse ? 0 : real);
            y = -y / normSquared + (inverse ? 0 : imaginary);
            close(x, nextX);
            close(y, nextY);
        }
    }
}

// Broad native comparisons use a fixed grid excluding points whose
// eight neighbors at distance eight texels change the classification.
function gridRecord(stop, { fraction, mu, width, height, pixels, bounds }) {
    const image = Buffer.from(pixels.buffer, pixels.byteOffset, pixels.byteLength);
    const offsets = [-8, 0, 8];
    const probes = [];
    for (let y = 32; y < height - 8; y += 64) {
        for (let x = 32; x < width - 8; x += 64) {
            const base = 4 * (y * width + x);
            const rgba = image.subarray(base, base + 4);
            if (!rgba.every(channel => channel === 0 || channel === 255)) continue;
            const key = image.readUInt32LE(base);
            if (offsets.every(dy => offsets.every(dx =>
                image.readUInt32LE(base + 4 * (dx + width * dy)) === key))) {
                probes.push([x, y, ...rgba]);
            }
        }
    }
    return JSON.stringify({ stop, p: fraction[0], q: fraction[1], mu, bbox: bounds,
        w: width, h: height, digest: sha256(image), probes });
}

function main() {
    const all = process.argv.length === 6 && process.argv[5] === '--all';
    assert(process.argv.length === 4 || process.argv.length === 5 || all,
        'Usage: node replay-maskit.cjs RUNTIME_JS MAIN_JS [EMPTY_DIRECTORY [--all]]');
    const inputs = checkedInputs(process.argv[2], process.argv[3]);
    const sample = observeHost(inputs);
    assert.deepEqual(reference.states.map(state => state.slider), [null, 1, 0, 0.5, 1.5, 2]);
    const captured = [];
    let initial;
    for (const expected of reference.states) {
        const result = sample(expected.slider, true);
        checkHost(expected, result);
        checkOrbits(expected, result);
        if (process.argv[4]) captured.push([String(expected.slider) + '.rgba', result.pixels]);
        if (expected.slider === null) initial = result;
        if (expected.slider === 0) {
            assert.throws(() => checkHost(expected, initial), assert.AssertionError);
            assert.deepEqual(initial.pixels, result.pixels);
        }
        if (expected.slider === 1) {
            assert.throws(() => checkHost(expected, { ...result, pixels: initial.pixels }),
                /Wrong classifier texel/);
        }
        if (expected.slider === 1.5) {
            assert.throws(() => checkOrbits(expected, result, -1), /Wrong horizontal shift/);
        }
        console.log(expected.slider ?? 'initial', result.fraction, result.mu, result.width, result.height);
    }
    let sweep = '';
    const grids = [];
    for (let tick = 0; tick <= 200; tick++) {
        const packet = sample(tick / 100, all);
        if (all) grids.push(gridRecord(tick / 100, packet));
        sweep += [tick, ...packet.fraction, ...packet.mu].join('\t') + '\n';
    }
    assert.equal(sha256(sweep), reference.sliderSweepSha256, 'Slider lookup drift');
    if (process.argv[4]) {
        captured.push(['slider.tsv', sweep]);
        if (all) {
            const gridText = grids.join('\n') + '\n';
            assert.equal(sha256(gridText), reference.gridSweepSha256, 'Classifier grid drift');
            captured.push(['sweep-all.jsonl', gridText]);
        }
        for (const [file, data] of captured) {
            writeFileSync(join(process.argv[4], file), data, { flag: 'wx' });
        }
    }
    console.log('PASS pinned host inputs, six Skia classifiers and analytical probes', inputs.digest);
    console.log('Browser, WGSL execution, Android and physical GPU: NOT_RUN by this test');
}

main();
