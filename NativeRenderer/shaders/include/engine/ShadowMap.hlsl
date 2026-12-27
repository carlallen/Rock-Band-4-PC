// How much of a light gets past what its shadow map holds: the mean of the 3x3 points around, each between the four
// texels at it. The game's own program looks at one texel, lit or not, whose squares are seen on what is near.
Texture2DArray gShadowMap : register(t5);
// `at`: the place in the map and its layer. `depth`: the camera's that drew it (its near and far parameters, x, z and
// w). `off`: what lies this much behind is not in the shadow, the game's own; `texel`: and a texel's size there.
float ShadowMapLit(float3 at, float distance, float3 depth, float off, float texel)
{
   uint width, height, layers;
   gShadowMap.GetDimensions(width, height, layers);
   float2 place = at.xy * float2(width, height) - 0.5f;
   int2 first = int2(floor(place)) - 1;
   float2 part = frac(place), size = float2(width, height);
   float4 across = float4(1.0f - part.x, 1.0f, 1.0f, part.x), down = float4(1.0f - part.y, 1.0f, 1.0f, part.y);
   float reach = distance - off - 1.5f * texel * abs(distance) * 2.0f / float(width), lit = 0.0f;
   for (int y = 0; y < 4; ++y)
      for (int x = 0; x < 4; ++x)
      {
         int2 p = clamp(first + int2(x, y), int2(0, 0), int2(size) - 1);
         float stored = gShadowMap.Load(int4(p, int(at.z), 0)).x;
         lit += reach > depth.y / (depth.x + depth.z * stored) ? 0.0f : across[x] * down[y];
      }
   return lit / 9.0f;
}
