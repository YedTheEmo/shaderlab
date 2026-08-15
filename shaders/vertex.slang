// shaderlab example vertex shader.
//
// shaderlab provides the fullscreen quad automatically; the vertex shader
// runs once per quad corner:
//
//   [[vk::location(0)]] float2  position   NDC position (-1..1)
//   [[vk::location(1)]] float2  uv         texture coordinate (0..1)

struct VertexOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
};

VertexOutput main(
    [[vk::location(0)]] float2 position,
    [[vk::location(1)]] float2 uv) {
  VertexOutput output;
  output.position = float4(position, 0.0, 1.0);
  output.uv = uv;
  return output;
}
