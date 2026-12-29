// RB4Recomp's own: what the rays of a frame found (RB4.exe's rb4/renderer/raytrace.cpp, host_shaders/rb4_rt_*.comp;
// rb4_ray_tracing), for the lit materials and engine/tiledlightsapplication.hlsl. One pixel in four has its own; a
// pixel is between the four around it that are on its surface. A light has the same number in every tile.
#ifndef RB4_RAY_TRACED_HLSL
#define RB4_RAY_TRACED_HLSL
Texture2D<uint4> gRays : register(t60);          // z: normal, depth slice, bit 20: no openness; w: the depth
Texture2D<float4> gRayBounce : register(t61);     // the light from around, and the openness
Texture2D<float4> gRayReflection : register(t62); // times its share, and the share: 0 where the ray met nothing
Texture2DArray<float4> gRaySeen : register(t63);  // how much of each light is seen, four lights a layer

static int2 sRayAt[4];
static float sRayShare[4];
static float sRayOpen;
static bool sRayNoOpen; // the rays did not look at the open space: the engine's ambient occlusion has it
static float3 sRayBounce;
static float4 sRayReflection;

// `depth`: linear, 1 the farthest. False: none of the rays is this surface's, everything seen.
bool LoadRays(uint2 p, float depth, float3 normal, float smoothness)
{
   uint2 size;
   gRays.GetDimensions(size.x, size.y);
   if (size.x == 0u)
   {
      // No rays were sent: each part of the ray tracing is off (Start > Graphics).
      for (uint k = 0; k < 4; ++k)
      {
         sRayAt[k] = int2(0, 0);
         sRayShare[k] = 0.0f;
      }
      sRayNoOpen = true;
      sRayOpen = 1.0f;
      sRayBounce = 0.0f;
      sRayReflection = 0.0f;
      return false;
   }
   // The rays' pixels are 2q + 1.
   float2 at = (float2(p) - 1.0f) * 0.5f;
   int2 first = int2(floor(at));
   float2 part = at - float2(first);
   float sum = 0.0f;
   uint i;
   sRayNoOpen = false;
   for (i = 0; i < 4; ++i)
   {
      int2 q = clamp(first + int2(i & 1, i >> 1), int2(0, 0), int2(size) - 1);
      sRayAt[i] = q;
      sRayShare[i] = 0.0f;
      uint4 r = gRays.Load(int3(q, 0));
      if (r.w == 0)
         continue;
      float2 xz = float2(r.z & 0xff, (r.z >> 8) & 0xff) / 255.0f * 2.0f - 1.0f;
      float3 n = float3(xz.x, sqrt(saturate(1.0f - dot(xz, xz))) * (((r.z >> 19) & 1) != 0 ? 1.0f : -1.0f), xz.y);
      float same = saturate(1.0f - abs(asfloat(r.w) - depth) / (0.03f * depth)) * saturate(dot(n, normal) * 2.5f - 1.25f);
      float2 near = lerp(1.0f - part, part, float2(i & 1, i >> 1));
      // (A little also of what is no nearer: the one on this surface may be the farthest of the four.)
      sRayShare[i] = same * (near.x * near.y + 0.02f);
      sum += sRayShare[i];
      sRayNoOpen = ((r.z >> 20) & 1) != 0;
   }
   if (sum < 0.001f)
   {
      // A strand or an edge: the nearest in depth of the 4x4 around it.
      float nearest = 0.1f * depth;
      int2 other = int2(-1, -1);
      for (i = 0; i < 16; ++i)
      {
         int2 q = clamp(first - 1 + int2(i & 3, i >> 2), int2(0, 0), int2(size) - 1);
         uint4 r = gRays.Load(int3(q, 0));
         float apart = abs(asfloat(r.w) - depth);
         if (r.w != 0 && apart < nearest)
         {
            nearest = apart;
            other = q;
            sRayNoOpen = ((r.z >> 20) & 1) != 0;
         }
      }
      for (i = 0; i < 4; ++i)
         sRayShare[i] = 0.0f;
      if (other.x < 0)
      {
         sRayOpen = 1.0f;
         sRayBounce = 0.0f;
         sRayReflection = 0.0f;
         return false;
      }
      sRayAt[0] = other;
      sRayShare[0] = sum = 1.0f;
   }
   float4 around = 0.0f;
   sRayReflection = 0.0f;
   for (i = 0; i < 4; ++i)
   {
      sRayShare[i] /= sum;
      if (sRayShare[i] > 0.0f)
      {
         around += sRayShare[i] * gRayBounce.Load(int3(sRayAt[i], 0));
         sRayReflection += sRayShare[i] * gRayReflection.Load(int3(sRayAt[i], 0));
      }
   }
   sRayBounce = around.rgb;
   sRayOpen = around.a;
   return true;
}
// How much of a light is seen, by its number among the frame's point or spot lights.
float RaySeen(uint id, bool spot)
{
   if (id >= (spot ? 44u : 20u))
      return 1.0f;
   uint light = spot ? 20u + id : id;
   float seen = 0.0f, sum = 0.0f;
   for (uint i = 0; i < 4; ++i)
   {
      if (sRayShare[i] > 0.0f)
      {
         seen += sRayShare[i] * gRaySeen.Load(int4(sRayAt[i], light >> 2, 0))[light & 3];
         sum += sRayShare[i];
      }
   }
   return sum > 0.0f ? seen : 1.0f;
}
#endif
