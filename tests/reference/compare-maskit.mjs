// Compare the first shader pass only. This harness takes an unmodified
// deployment bundle as data and never evaluates its JavaScript.
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {readFileSync} from 'node:fs';
import {join} from 'node:path';

assert.equal(process.argv.length, 6,
    'Usage: node compare-maskit.mjs MAY_MAIN_JS CLASSIFIER_DIR GLES_CAPTURE_DIR CASE');
const [bundlePath, maps, captures] = process.argv.slice(2);
const sha = bytes => createHash('sha256').update(bytes).digest('hex');
const bundle = readFileSync(bundlePath);
assert.equal(sha(bundle), '75184bcbdf8188534c4708d96a376b24aa3bdd98ca0dfdabf6408b2622a3782c');
const shaders = [...bundle.toString().matchAll(/createShaderModule\(\{code:("(?:[^"\\]|\\.)*")\}\)/g)];
assert.equal(shaders.length, 6);
const states = JSON.parse(readFileSync(new URL('maskit.json', import.meta.url))).states;
const {create, globals} = await import(process.env.INDRAS_WEBGPU_MODULE || 'webgpu');
Object.assign(globalThis, globals);
const gpu = create(['backend=vulkan']);
const adapter = await gpu.requestAdapter();
assert(adapter, 'WebGPU adapter unavailable');
console.log(adapter.info.description, sha(bundle));
const device = await adapter.requestDevice();
device.pushErrorScope('validation');
const [vertex, fragment] = shaders.slice(0, 2).map(([, text]) =>
    device.createShaderModule({code: JSON.parse(text)}));
const pipeline = device.createRenderPipeline({
    layout: 'auto',
    vertex: {module: vertex, entryPoint: 'main', buffers: [
        {arrayStride: 8, attributes: [{shaderLocation: 0, offset: 0, format: 'float32x2'}]}
    ]},
    fragment: {module: fragment, entryPoint: 'main', targets: [{format: 'rgba8unorm'}]},
    primitive: {topology: 'triangle-list'}
});

function texture(width, height, pixels) {
    assert.equal(pixels.length, width * height * 4);
    const t = device.createTexture({
        size: [width, height], format: 'rgba8unorm',
        usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST
    });
    device.queue.writeTexture({texture: t}, pixels, {bytesPerRow: 4 * width}, [width, height]);
    return t.createView();
}

function buffer(data, usage) {
    const b = device.createBuffer({size: data.byteLength, usage: usage | GPUBufferUsage.COPY_DST});
    device.queue.writeBuffer(b, 0, data);
    return b;
}

function group(index, resources) {
    return device.createBindGroup({
        layout: pipeline.getBindGroupLayout(index),
        entries: resources.map((resource, binding) => ({binding, resource}))
    });
}

// A diagnostic palette labels the upper and lower escapes red and green.
// Blue encodes the palette column (reversed for the upper branch). The
// deployed shader samples columns quadratically and saturates from step 14.
const palette = new Uint8Array(256 * 256 * 4);
for (let row = 0; row < 256; ++row) {
    for (let k = 0; k < 256; ++k) {
        palette.set(row < 192 ? [255, 0, 255 - k, 255] : [0, 255, k, 255], (row * 256 + k) * 4);
    }
}
const vertices = buffer(Float32Array.of(-1, -1, -1, 1, 1, 1, 1, -1), GPUBufferUsage.VERTEX);
const indices = buffer(Uint32Array.of(0, 1, 2, 0, 3, 2), GPUBufferUsage.INDEX);
const sampler = device.createSampler({magFilter: 'linear', minFilter: 'linear', mipmapFilter: 'linear'});
const images = group(1, [sampler, texture(1, 1, new Uint8Array(4)), sampler, texture(256, 256, palette)]);
const n = 385;
const stride = Math.ceil(n * 4 / 256) * 256;
const encoder = device.createCommandEncoder();

function render(slider, camera) {
    const state = states.find(s => s.slider === slider);
    const canvas = readFileSync(join(maps, slider + '.rgba'));
    assert.equal(sha(canvas), state.classifierSha256);
    const map = texture(...state.size, canvas);
    const [x, y] = state.mu;
    const params = new Float32Array(88);
    // Same group, classifier and shift uniforms as replay-maskit.cjs.
    params.set([y, 0, 0, 0, -x, -1, -1, 0, 1, 2, 0, 1, 0, 0, 0, 0, y, -x], 16);
    params.set([-2.5, -2.5, 5, 5], 36);
    params.set([1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1], 44);
    params.set([1, 1, 0, 0], 60);
    params.set(state.bounds, 64);
    // Disable shadow dimming and route the second palette to row seven.
    params.set([2, 1, 0, 0, 6, 0, 2, 1, 7, 1, 2, 1], 72);
    params.set(camera, 84);
    const uniforms = buffer(params, GPUBufferUsage.UNIFORM);
    const target = device.createTexture({
        size: [n, n], format: 'rgba8unorm',
        usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.COPY_SRC
    });
    const pass = encoder.beginRenderPass({colorAttachments: [{
        view: target.createView(), loadOp: 'clear', storeOp: 'store', clearValue: [1, 1, 1, 1]
    }]});
    pass.setPipeline(pipeline);
    pass.setBindGroup(0, group(0, [{buffer: uniforms}]));
    pass.setBindGroup(1, images);
    pass.setBindGroup(2, group(2, [sampler, map]));
    pass.setVertexBuffer(0, vertices);
    pass.setIndexBuffer(indices, 'uint32');
    pass.drawIndexed(6);
    pass.end();
    const bytes = device.createBuffer({size: n * stride, usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ});
    encoder.copyTextureToBuffer({texture: target}, {buffer: bytes, bytesPerRow: stride}, [n, n]);
    return bytes;
}

async function compare(name, buffer) {
    await buffer.mapAsync(GPUMapMode.READ);
    const raw = new Uint8Array(buffer.getMappedRange());
    const wgsl = Buffer.alloc(n * n * 4);
    // Row zero of the offscreen WGSL image corresponds to the bottom of
    // the final quad, which is also row zero of the GLES readback.
    for (let y = 0; y < n; ++y) wgsl.set(raw.subarray(y * stride, y * stride + 4 * n), y * n * 4);
    buffer.unmap();
    const gl = readFileSync(join(captures, name + '.rgba'));
    assert.equal(gl.length, wgsl.length);
    let wrongSide = 0, different = 0, late = 0;
    for (let p = 0; p < wgsl.length; p += 4) {
        let side, bucket;
        if (wgsl[p + 3] === 0) {
            side = 0;
            bucket = 250;
        } else {
            assert.equal(wgsl[p + 3], 255);
            assert.equal(wgsl[p] + wgsl[p + 1], 255);
            assert(wgsl[p] === 0 || wgsl[p] === 255);
            side = wgsl[p] ? 2 : 1;
            const b = wgsl[p + 2];
            bucket = b === 0 ? 0 : b === 255 ? 14 : Math.round(Math.sqrt((b + 0.5) * 175 / 256));
            if (bucket === 14) ++late;
        }
        assert(gl[p + 1] <= 2 && gl[p + 2] <= 7 && gl[p + 3] === 255);
        assert(gl[p + 1] === 0 ? gl[p] === 250 : gl[p] < 250);
        if (gl[p + 1] !== side) ++wrongSide;
        if (gl[p + 1] !== side || (side && Math.min(14, gl[p]) !== bucket)) ++different;
    }
    console.log(JSON.stringify({name, pixels: n * n, wrongSide, different, late,
        wgsl: sha(wgsl), gles: sha(gl)}));
    return different;
}

const cases = [['opening', null], ['zero', 0], ['half', 0.5], ['one', 1],
               ['shift', 1.5], ['two', 2], ['camera', 1.5, [0.15, 0.1, 0.9, 0.9]]];
try {
    const selection = cases.filter(([name]) => name === process.argv[5]);
    assert.equal(selection.length, 1, 'Unknown case');
    const [name, slider, camera = [0, 0, 1, 1]] = selection[0];
    const frame = render(slider, camera);
    device.queue.submit([encoder.finish()]);
    // Work around an early-map crash in the Node Dawn binding. mapAsync
    // below still waits for each GPU copy and is the completion signal.
    await new Promise(resolve => setTimeout(resolve, 1200));
    const error = await device.popErrorScope();
    if (error) throw new Error(error.message);
    const different = await compare(name, frame);
    // A coarse regression guard. Always report individual differences.
    assert(different < 0.01 * n * n, 'At least 1% side or step disagreement for ' + name);
} finally {
    device.destroy();
}
