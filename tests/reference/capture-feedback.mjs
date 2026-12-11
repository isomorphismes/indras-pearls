import fs from "node:fs";
import crypto from "node:crypto";
const {create, globals} = await import(process.env.INDRAS_WEBGPU_MODULE || "webgpu");

const [bundle, outputPrefix, pose] = process.argv.slice(2);
const sine = pose === "original" ? Math.sin(Math.PI / 4.2) :
  pose === "fuchsian" ? Math.sin(Math.PI / 4) : Number(pose);
const cosine = pose === "original" ? Math.cos(Math.PI / 4.2) :
  pose === "fuchsian" ? Math.cos(Math.PI / 4) : Math.sqrt(1 - sine * sine);
const bundleBytes = fs.readFileSync(bundle);
const gitBlob = crypto.createHash("sha1")
  .update(Buffer.from("blob " + bundleBytes.length + "\0"))
  .update(bundleBytes).digest("hex");
if (gitBlob !== "07e4ef205f9b18e5d1495c44ca3ec9167a298f42") {
  throw new Error("unexpected reference Git blob " + gitBlob);
}
const patterns = [...bundleBytes.toString().matchAll(/createShaderModule\(\{code:("(?:[^"\\]|\\.)*")\}\)/g)];
if (patterns.length !== 6) throw new Error("unexpected shader count");
Object.assign(globalThis, globals);
const gpu = create(["backend=vulkan"]);
const adapter = await gpu.requestAdapter();
if (!adapter) throw new Error("WebGPU adapter unavailable");
const device = await adapter.requestDevice();
const queue = device.queue;
console.log({adapter: adapter.info.description, gitBlob, pose});
const [vertex, fragment] = patterns.slice(0, 2).map(([, shader]) =>
  device.createShaderModule({code: JSON.parse(shader)})
);
device.pushErrorScope("validation");
const pipeline = device.createRenderPipeline({
  layout: "auto",
  vertex: {
    module: vertex, entryPoint: "main",
    buffers: [{arrayStride: 8, attributes: [{shaderLocation: 0, offset: 0, format: "float32x2"}]}],
  },
  fragment: {module: fragment, entryPoint: "main", targets: [{format: "rgba8unorm"}]},
  primitive: {topology: "triangle-list"},
});
function gpuBuffer(data, usage) {
  const buffer = device.createBuffer({size: data.byteLength, usage: usage | GPUBufferUsage.COPY_DST});
  queue.writeBuffer(buffer, 0, data);
  return buffer;
}
function group(index, resources) {
  return device.createBindGroup({
    layout: pipeline.getBindGroupLayout(index),
    entries: resources.map((resource, binding) => ({binding, resource})),
  });
}
const vertices = gpuBuffer(Float32Array.of(-1, -1, -1, 1, 1, 1, 1, -1), GPUBufferUsage.VERTEX);
const indices = gpuBuffer(Uint32Array.of(0, 1, 2, 0, 3, 2), GPUBufferUsage.INDEX);
const sampler = device.createSampler({magFilter: "linear", minFilter: "linear", mipmapFilter: "linear"});
const unused = device.createTexture({size: [1, 1], format: "rgba8unorm", usage: GPUTextureUsage.TEXTURE_BINDING});
const width = 257;
const height = 243;
const size = [width, height];
const input = device.createTexture({
  size, format: "rgba8unorm",
  usage: GPUTextureUsage.COPY_DST | GPUTextureUsage.TEXTURE_BINDING,
});
const output = device.createTexture({
  size, format: "rgba8unorm",
  usage: GPUTextureUsage.COPY_SRC | GPUTextureUsage.RENDER_ATTACHMENT,
});
const imageBindings = group(1, [sampler, input.createView(), sampler, unused.createView()]);
const classifyBindings = group(2, [sampler, unused.createView()]);
const stride = 256 * Math.ceil(width * 4 / 256);
const observations = [];
const encoder = device.createCommandEncoder();
const hostPacket = new Float32Array(88);
if (pose === "kissing" || pose === "kissing-end") {
  const initial = Math.SQRT2;
  const x = pose === "kissing" ? initial : initial - 0.2;
  const y = pose === "kissing" ? initial : initial - 0.1;
  const r = Math.round(1000 * Math.sqrt(x*x - 1)) / 1000;
  const n = Math.round(1000 * Math.sqrt(y*y - 1)) / 1000;
  const half = 1 / (r * n);
  const lambda = half + Math.sqrt(half * half - 1);
  const W = lambda * y / n;
  const V = x / r;
  hostPacket.set([0, -W, lambda/n, 0, 0, W, lambda/n, 0, -V, 0, 1/r, 0, V, 0, 1/r, 0]);
  hostPacket.set([y, 0, 0, y, 0, lambda*n, -n/lambda, 0, x, r, r, x], 16);
  hostPacket.set([-3.75, -3.75, 7.5, 7.5], 36);
} else if (pose === "apollonian" || pose === "apollonian-mid") {
  const depth = pose === "apollonian" ? 1 : 0.8;
  hostPacket.set([0, 0, -1, 0, 0, -0.25, 0.25, 0, -1, -depth, depth, 0, 1, -depth, depth, 0]);
  hostPacket.set([1, 0, 0, 1, 0, 0, 2, 0, 1, 1, 1, 1, -depth, 0, 0, depth], 16);
  hostPacket.set([-3.75, -3.75, 7.5, 7.5], 36);
} else {
  const center = 1 / cosine;
  const radius = sine / cosine;
  hostPacket.set([0, -center, radius, 0, 0, center, radius, 0, -center, 0, radius, 0, center, 0, radius, 0]);
  hostPacket.set([1 / sine, 0, 0, 1 / sine], 16);
  hostPacket.set([0, cosine / sine, -cosine / sine, 0], 20);
  hostPacket.set([1 / sine, cosine / sine, cosine / sine, 1 / sine], 24);
  hostPacket.set([-1.5, -1.5, 3, 3], 36);
}

for (let iteration = 0; iteration < 20; ++iteration) {
  hostPacket[40] = iteration;
  const uniforms = gpuBuffer(hostPacket, GPUBufferUsage.UNIFORM);
  const pass = encoder.beginRenderPass({
    colorAttachments: [{view: output.createView(), loadOp: "load", storeOp: "store"}],
  });
  pass.setPipeline(pipeline);
  pass.setBindGroup(0, group(0, [{buffer: uniforms}]));
  pass.setBindGroup(1, imageBindings);
  pass.setBindGroup(2, classifyBindings);
  pass.setVertexBuffer(0, vertices);
  pass.setIndexBuffer(indices, "uint32");
  pass.drawIndexed(6);
  pass.end();
  encoder.copyTextureToTexture({texture: output}, {texture: input}, size);
  if (iteration <= 2 || iteration === 19) {
    const buffer = device.createBuffer({
      size: stride * height,
      usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ,
    });
    encoder.copyTextureToBuffer({texture: output}, {buffer, bytesPerRow: stride}, size);
    observations.push([iteration, buffer]);
  }
}
queue.submit([encoder.finish()]);
const validationError = await device.popErrorScope();
if (validationError) throw new Error(validationError.message);
await new Promise(resolve => setTimeout(resolve, 1400));
for (const [iteration, buffer] of observations) {
  await buffer.mapAsync(GPUMapMode.READ);
  const source = new Uint8Array(buffer.getMappedRange());
  const result = Buffer.alloc(width * height * 4);
  // Preserve GLES's bottom-first readback convention for comparison.
  for (let y = 0; y < height; ++y) {
    result.set(source.subarray(y * stride, y * stride + width * 4), (height - 1 - y) * width * 4);
  }
  fs.writeFileSync(outputPrefix + "-" + iteration + ".rgba", result);
  buffer.unmap();
}
device.destroy();
