// shaderlab example fragment shader.
//
// The shaderlab environment block is declared by shaders that want the
// runtime facilities. It is always bound at descriptor set 0, binding 0:
//
//   struct ShaderlabEnvironment {
//     float2 resolution;  // window size in pixels
//     float  time;        // seconds since shaderlab started
//     uint   frame;       // frame index, 0-based
//   };

struct ShaderlabEnvironment {
  float2 resolution;
  float time;
  uint frame;
};

[[vk::binding(0, 0)]]
ConstantBuffer<ShaderlabEnvironment> shaderlab;

float4 main(float2 uv : TEXCOORD0) : SV_Target {
  float2 aspect =
      float2(shaderlab.resolution.x / shaderlab.resolution.y, 1.0);
  float3 color =
      0.5 + 0.5 * cos(6.2831853 * (shaderlab.time * 0.3 +
                                   float3((uv.x - 0.5) * aspect.x, uv.y - 0.5,
                                          0.0)));
  return float4(color, 1.0);
}
