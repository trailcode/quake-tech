#include <render/sky.h> // lesson 02

#include <glm/gtc/matrix_inverse.hpp>

namespace qt
{

namespace
{
constexpr WGPUTextureFormat c_depth_format = WGPUTextureFormat_Depth32Float;

// Mirrors `struct SkyUniforms` in the shader below.
struct Sky_uniforms_gpu
{
  glm::mat4 inv_view_proj;
  glm::vec4 params; // x star brightness, y nebula, z planet on
};
static_assert(sizeof(Sky_uniforms_gpu) == 80, "Sky_uniforms_gpu must match the WGSL SkyUniforms layout");

const char* c_sky_wgsl = R"(
struct SkyUniforms {
  inv_view_proj : mat4x4f,
  params : vec4f,
};

@group(0) @binding(0) var<uniform> sky_u : SkyUniforms;

struct SkyVsOut {
  @builtin(position) pos : vec4f,
  @location(0) ndc : vec2f,
};

@vertex
fn vs_sky(@builtin(vertex_index) i : u32) -> SkyVsOut {
  var p = array<vec2f, 3>(vec2f(-1.0, -1.0), vec2f(3.0, -1.0), vec2f(-1.0, 3.0));
  var o : SkyVsOut;
  o.pos = vec4f(p[i], 1.0, 1.0);
  o.ndc = p[i];
  return o;
}

fn hash13(p_in : vec3f) -> f32 {
  var p = fract(p_in * 0.1031);
  p = p + dot(p, p.zyx + 31.32);
  return fract((p.x + p.y) * p.z);
}

fn hash33(p_in : vec3f) -> vec3f {
  var p = fract(p_in * vec3f(0.1031, 0.1030, 0.0973));
  p = p + dot(p, p.yxz + 33.33);
  return fract((p.xxy + p.yxx) * p.zyx);
}

fn vnoise(p : vec3f) -> f32 {
  let i = floor(p);
  let f = fract(p);
  let u = f * f * (3.0 - 2.0 * f);
  let a = hash13(i);
  let b = hash13(i + vec3f(1.0, 0.0, 0.0));
  let c = hash13(i + vec3f(0.0, 1.0, 0.0));
  let d = hash13(i + vec3f(1.0, 1.0, 0.0));
  let e = hash13(i + vec3f(0.0, 0.0, 1.0));
  let g = hash13(i + vec3f(1.0, 0.0, 1.0));
  let h = hash13(i + vec3f(0.0, 1.0, 1.0));
  let k = hash13(i + vec3f(1.0, 1.0, 1.0));
  return mix(mix(mix(a, b, u.x), mix(c, d, u.x), u.y), mix(mix(e, g, u.x), mix(h, k, u.x), u.y), u.z);
}

fn fbm(p_in : vec3f) -> f32 {
  var p = p_in;
  var amp = 0.5;
  var sum = 0.0;
  for (var i = 0; i < 5; i = i + 1) {
    sum = sum + amp * vnoise(p);
    p = p * 2.03 + vec3f(1.7, 9.2, 3.1);
    amp = amp * 0.5;
  }
  return sum;
}

// One layer of point stars: jittered cells on a sphere shell, color from a hot-to-cool temperature ramp.
fn star_layer(dir : vec3f, scale : f32, seed : f32, density : f32, size : f32) -> vec3f {
  let p = dir * scale;
  let cell = floor(p);
  let f = fract(p);
  let h = hash33(cell + vec3f(seed));
  if (h.x > density) {
    return vec3f(0.0);
  }
  let center = vec3f(0.2) + 0.6 * hash33(cell + vec3f(seed + 17.0));
  let d = length(f - center);
  let s = size * (0.5 + h.y);
  let core = 1.0 - smoothstep(0.0, s, d);
  let glow = 1.0 - smoothstep(0.0, s * 3.0, d);
  let temp = hash13(cell + vec3f(seed + 41.0));
  let warm = vec3f(1.0, 0.72, 0.5);
  let cool = vec3f(0.65, 0.8, 1.0);
  let tint = mix(warm, cool, temp);
  return tint * (core * core * 2.0 + glow * glow * 0.35) * (0.4 + 1.2 * h.z);
}

fn ray_sphere(dir : vec3f, center : vec3f, radius : f32) -> f32 {
  // Ray from the origin along unit dir. Returns the near hit distance, or -1 on a miss.
  let b = dot(dir, center);
  let c = dot(center, center) - radius * radius;
  let disc = b * b - c;
  if (disc < 0.0 || b < 0.0) {
    return -1.0;
  }
  return b - sqrt(disc);
}

@fragment
fn fs_sky(in : SkyVsOut) -> @location(0) vec4f {
  let far_h = sky_u.inv_view_proj * vec4f(in.ndc, 1.0, 1.0);
  let near_h = sky_u.inv_view_proj * vec4f(in.ndc, 0.0, 1.0);
  let dir = normalize(far_h.xyz / far_h.w - near_h.xyz / near_h.w);

  let star_gain = sky_u.params.x;
  let nebula_gain = sky_u.params.y;
  let show_planet = sky_u.params.z > 0.5;

  // Galactic plane: stars and gas concentrate around it.
  let galaxy_n = normalize(vec3f(0.30, -0.40, 0.85));
  let gl = dot(dir, galaxy_n);
  let band = exp(-gl * gl * 9.0);

  // Deep space base: near black with a faint blue-violet lift toward the band.
  var col = vec3f(0.004, 0.005, 0.012) + vec3f(0.010, 0.008, 0.020) * band;

  // Nebula clouds: two warped fbm fields tinted teal, magenta, and a little ember orange.
  let n1 = fbm(dir * 1.9 + vec3f(3.1, 1.2, 7.7));
  let n2 = fbm(dir * 3.7 + vec3f(11.0, 5.0, 2.0) + n1 * 1.6);
  let n3 = fbm(dir * 7.5 + vec3f(4.0, 9.0, 1.0) + n2 * 1.2);
  let cloud = smoothstep(0.38, 0.85, n1) * (0.25 + 0.75 * n2);
  let teal = vec3f(0.04, 0.32, 0.52);
  let magenta = vec3f(0.55, 0.10, 0.50);
  let ember = vec3f(0.85, 0.35, 0.10);
  var neb = mix(teal, magenta, smoothstep(0.30, 0.70, n2));
  neb = mix(neb, ember, smoothstep(0.60, 0.85, n3) * 0.6);
  let dust = 1.0 - 0.65 * smoothstep(0.45, 0.80, fbm(dir * 5.0 + vec3f(8.0, 2.0, 6.0)));
  col = col + neb * cloud * (0.35 + 1.4 * band) * dust * nebula_gain;
  col = col + vec3f(0.55, 0.50, 0.65) * band * n3 * 0.10 * nebula_gain;

  // Stars: three layers, denser near the galactic band.
  let dens = 0.55 + 0.35 * band;
  var stars = star_layer(dir, 26.0, 3.0, 0.45 * dens, 0.10);
  stars = stars + star_layer(dir, 64.0, 11.0, 0.60 * dens, 0.09);
  stars = stars + star_layer(dir, 150.0, 23.0, 0.75 * dens, 0.08);
  stars = stars + star_layer(dir, 340.0, 37.0, 0.80 * dens, 0.08) * 0.7;
  col = col + stars * star_gain * (1.0 - 0.5 * clamp(cloud, 0.0, 1.0) * 0.4);

  if (show_planet) {
    let sun_dir = normalize(vec3f(-0.75, -0.10, 0.55));

    // Sun: a hot disc with a soft corona.
    let sd = max(dot(dir, sun_dir), 0.0);
    col = col + vec3f(1.0, 0.92, 0.78) * (pow(sd, 1800.0) * 6.0 + pow(sd, 90.0) * 0.35 + pow(sd, 8.0) * 0.04);

    // Ringed planet at unit distance. Ray-sphere in direction space.
    let pc = normalize(vec3f(0.55, 0.65, 0.30));
    let pr = 0.16;
    let axis = normalize(vec3f(0.25, -0.30, 1.0));
    let ts = ray_sphere(dir, pc, pr);

    // Ring plane through the planet center, normal along the axis.
    var ring_t = -1.0;
    let denom = dot(dir, axis);
    if (abs(denom) > 1.0e-4) {
      ring_t = dot(pc, axis) / denom;
    }
    var ring_a = 0.0;
    var ring_col = vec3f(0.0);
    if (ring_t > 0.0) {
      let hp = dir * ring_t - pc;
      let rr = length(hp) / pr;
      if (rr > 1.30 && rr < 2.30) {
        let bands = 0.5 + 0.5 * sin(rr * 55.0 + 4.0 * vnoise(vec3f(rr * 20.0, 1.0, 2.0)));
        let gap = 1.0 - smoothstep(0.0, 0.03, abs(rr - 1.78));
        ring_a = (0.25 + 0.55 * bands) * (1.0 - gap * 0.9) * smoothstep(1.30, 1.38, rr) * (1.0 - smoothstep(2.20, 2.30, rr));
        // Planet shadow on the rings.
        let o = hp;
        let b2 = dot(o, sun_dir);
        let c2 = dot(o, o) - pr * pr;
        var lit = 1.0;
        if (b2 < 0.0 && b2 * b2 - c2 > 0.0) {
          lit = 0.12;
        }
        ring_col = vec3f(0.80, 0.72, 0.58) * (0.15 + 0.85 * lit);
      }
    }

    if (ts > 0.0) {
      let n = normalize(dir * ts - pc);
      let lat = dot(n, axis);
      let warp = fbm(n * 3.0 + vec3f(1.0, 2.0, 3.0));
      let stripes = 0.5 + 0.5 * sin(lat * 14.0 + warp * 6.0);
      let base = mix(vec3f(0.10, 0.28, 0.52), vec3f(0.78, 0.88, 0.92), stripes * (0.5 + 0.5 * warp));
      let ndl = max(dot(n, sun_dir), 0.0);
      let rim = pow(1.0 - max(dot(n, -dir), 0.0), 3.0);
      let atmo = vec3f(0.35, 0.65, 1.0) * rim * (0.2 + 0.8 * smoothstep(-0.2, 0.6, dot(n, sun_dir)));
      col = base * (0.02 + 1.1 * ndl) + atmo;
    } else {
      // Atmosphere halo just outside the limb.
      let b = dot(dir, pc);
      let closest = length(dir * b - pc) / pr;
      if (b > 0.0 && closest < 1.25) {
        let halo = exp(-(closest - 1.0) * 14.0) * 0.35;
        col = col + vec3f(0.25, 0.5, 1.0) * halo;
      }
    }
    if (ring_a > 0.0 && (ts < 0.0 || ring_t < ts)) {
      col = mix(col, ring_col, ring_a);
    }

    // A small grey moon.
    let mc = normalize(vec3f(0.10, 0.95, 0.25));
    let mr = 0.035;
    let tm = ray_sphere(dir, mc, mr);
    if (tm > 0.0) {
      let n = normalize(dir * tm - mc);
      let crater = fbm(n * 9.0);
      let ndl = max(dot(n, sun_dir), 0.0);
      col = vec3f(0.62, 0.60, 0.58) * (0.5 + 0.7 * crater) * (0.015 + 1.0 * ndl);
    }
  }

  // Soft shoulder so bright stars and the sun do not clip hard.
  col = col / (1.0 + 0.25 * col);
  return vec4f(col, 1.0);
}
)";

WGPUShaderModule create_shader_module_(WGPUDevice device, const char* code)
{
  WGPUShaderSourceWGSL wgsl = {};
  wgsl.chain.sType          = WGPUSType_ShaderSourceWGSL;
  wgsl.code                 = {code, WGPU_STRLEN};

  WGPUShaderModuleDescriptor desc = {};
  desc.nextInChain                = &wgsl.chain;
  return wgpuDeviceCreateShaderModule(device, &desc);
}
} // namespace

bool Sky_renderer::init(WGPUDevice device, WGPUTextureFormat color_format, std::string& error)
{
  if (!device)
  {
    error = "Sky: WGPUDevice is null";
    return false;
  }

  m_device = device;
  m_queue  = wgpuDeviceGetQueue(m_device);

  WGPUShaderModule shader = create_shader_module_(m_device, c_sky_wgsl);
  if (!shader)
  {
    error = "Sky: failed to create WGSL shader module";
    return false;
  }

  WGPUBufferDescriptor ubo_desc = {};
  ubo_desc.usage                = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
  ubo_desc.size                 = sizeof(Sky_uniforms_gpu);
  ubo_desc.mappedAtCreation     = false;
  m_uniform[0]                  = wgpuDeviceCreateBuffer(m_device, &ubo_desc);
  m_uniform[1]                  = wgpuDeviceCreateBuffer(m_device, &ubo_desc);

  WGPUBindGroupLayoutEntry bgl_entry = {};
  bgl_entry.binding                  = 0;
  bgl_entry.visibility               = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
  bgl_entry.buffer.type              = WGPUBufferBindingType_Uniform;
  bgl_entry.buffer.minBindingSize    = sizeof(Sky_uniforms_gpu);

  WGPUBindGroupLayoutDescriptor bgl_desc = {};
  bgl_desc.entryCount                    = 1;
  bgl_desc.entries                       = &bgl_entry;
  m_bgl                                  = wgpuDeviceCreateBindGroupLayout(m_device, &bgl_desc);

  for (int i = 0; i < 2; ++i)
  {
    WGPUBindGroupEntry bg_entry = {};
    bg_entry.binding            = 0;
    bg_entry.buffer             = m_uniform[i];
    bg_entry.offset             = 0;
    bg_entry.size               = sizeof(Sky_uniforms_gpu);

    WGPUBindGroupDescriptor bg_desc = {};
    bg_desc.layout                  = m_bgl;
    bg_desc.entryCount              = 1;
    bg_desc.entries                 = &bg_entry;
    m_bind_group[i]                 = wgpuDeviceCreateBindGroup(m_device, &bg_desc);
  }

  WGPUPipelineLayoutDescriptor pll_desc = {};
  pll_desc.bindGroupLayoutCount         = 1;
  pll_desc.bindGroupLayouts             = &m_bgl;
  m_layout                              = wgpuDeviceCreatePipelineLayout(m_device, &pll_desc);

  WGPUColorTargetState color_target = {};
  color_target.format               = color_format;
  color_target.writeMask            = WGPUColorWriteMask_All;

  WGPUFragmentState fragment = {};
  fragment.module            = shader;
  fragment.entryPoint        = {"fs_sky", WGPU_STRLEN};
  fragment.targetCount       = 1;
  fragment.targets           = &color_target;

  // Always passes and never writes: the sky is a backdrop that the scene overwrites.
  WGPUStencilFaceState stencil_face = {};
  stencil_face.compare              = WGPUCompareFunction_Always;
  stencil_face.failOp               = WGPUStencilOperation_Keep;
  stencil_face.depthFailOp          = WGPUStencilOperation_Keep;
  stencil_face.passOp               = WGPUStencilOperation_Keep;

  WGPUDepthStencilState depth_state = {};
  depth_state.format                = c_depth_format;
  depth_state.depthWriteEnabled     = WGPUOptionalBool_False;
  depth_state.depthCompare          = WGPUCompareFunction_Always;
  depth_state.stencilFront          = stencil_face;
  depth_state.stencilBack           = stencil_face;
  depth_state.stencilReadMask       = 0xFFFFFFFFu;
  depth_state.stencilWriteMask      = 0xFFFFFFFFu;

  WGPURenderPipelineDescriptor desc = {};
  desc.layout                       = m_layout;
  desc.vertex.module                = shader;
  desc.vertex.entryPoint            = {"vs_sky", WGPU_STRLEN};
  desc.vertex.bufferCount           = 0;
  desc.fragment                     = &fragment;
  desc.primitive.topology           = WGPUPrimitiveTopology_TriangleList;
  desc.primitive.frontFace          = WGPUFrontFace_CCW;
  desc.primitive.cullMode           = WGPUCullMode_None;
  desc.depthStencil                 = &depth_state;
  desc.multisample.count            = 1;
  desc.multisample.mask             = ~0u;
  m_pipeline                        = wgpuDeviceCreateRenderPipeline(m_device, &desc);

  wgpuShaderModuleRelease(shader);

  if (!m_pipeline || !m_uniform[0] || !m_uniform[1] || !m_bind_group[0] || !m_bind_group[1] || !m_bgl || !m_layout)
  {
    error = "Sky: failed to create pipeline resources";
    shutdown();
    return false;
  }

  return true;
}

void Sky_renderer::shutdown()
{
  if (m_pipeline)
  {
    wgpuRenderPipelineRelease(m_pipeline);
    m_pipeline = nullptr;
  }

  if (m_layout)
  {
    wgpuPipelineLayoutRelease(m_layout);
    m_layout = nullptr;
  }
  for (int i = 0; i < 2; ++i)
  {
    if (m_bind_group[i])
    {
      wgpuBindGroupRelease(m_bind_group[i]);
      m_bind_group[i] = nullptr;
    }

    if (m_uniform[i])
    {
      wgpuBufferRelease(m_uniform[i]);
      m_uniform[i] = nullptr;
    }
  }
  if (m_bgl)
  {
    wgpuBindGroupLayoutRelease(m_bgl);
    m_bgl = nullptr;
  }

  if (m_queue)
  {
    wgpuQueueRelease(m_queue);
    m_queue = nullptr;
  }
  m_device = nullptr;
}

void Sky_renderer::draw(WGPURenderPassEncoder pass, const glm::mat4& view_proj, int bank)
{
  if (!pass || !m_pipeline || !options.enabled)
    return;
  else
  {
    const size_t idx = bank == 0 ? 0 : 1;

    Sky_uniforms_gpu u;
    u.inv_view_proj = glm::inverse(view_proj);
    u.params        = glm::vec4(options.star_brightness, options.nebula, options.planet ? 1.0f : 0.0f, 0.0f);
    wgpuQueueWriteBuffer(m_queue, m_uniform[idx], 0, &u, sizeof(u));

    wgpuRenderPassEncoderSetPipeline(pass, m_pipeline);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, m_bind_group[idx], 0, nullptr);
    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
  }
}

} // namespace qt
