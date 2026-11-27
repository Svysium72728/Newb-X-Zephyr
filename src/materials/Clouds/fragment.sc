$input v_color0
#include <newb/config.h>
#if NL_CLOUD_TYPE >= 2
  $input v_color1, v_color2, v_dayFactor
#endif

#include <bgfx_shader.sh>
#include <newb/main.sh>

uniform vec4 CameraPosition;

#if NL_CLOUD_TYPE == 4
uniform vec4 TimeOfDay;
SAMPLER2D_AUTOREG(s_BlockCloudNoise);

float cloudTex(highp vec2 q, vec2 sharp) {
  highp vec2 c = q - 0.5;
  highp vec2 i = floor(c);
  vec2 f = clamp((fract(c) - 0.5) * sharp + 0.5, 0.0, 1.0);
  return texture2D(s_BlockCloudNoise, (i + f + 0.5) / 256.0).r;
}

// one layer of block clouds, returns premultiplied color and alpha
vec4 blockCloudLayer(vec3 vDir, highp vec2 camPos, highp float t, float height, float thick, int steps, float stepAlpha, float speed, highp vec2 offset, float cover, vec3 under, vec3 top) {
  // grid repeats every 256 cells, 1280 and 1280*0.4 are multiples of it
  highp float wt = mod(t * speed, 1280.0);
  highp vec2 origin = mod(camPos / NL_CLOUD4_CELL + vec2(wt, wt * 0.4) + offset, vec2_splat(256.0));
  highp vec2 base = vDir.xz * (height / (NL_CLOUD4_CELL * vDir.y));

  float dh = 1.0 / float(steps);
  highp vec2 dq = base * (thick * dh);
  highp vec2 q = origin + base + dq * 0.5;
  float h = 0.5 * dh;

  float acc = 0.0;
  float accH = 0.0;

  for (int i = 0; i < steps; i++) {
    float big = cloudTex(q * vec2(0.25, 0.5) + vec2(37.0, 17.0), vec2(24.0, 12.0));
    float fine = cloudTex(q, vec2_splat(6.0));
    float a = step(cover, mix(big, fine, 0.36)) * stepAlpha * (1.0 - acc);
    acc += a;
    accH += a * h;
    if (acc > 0.96) break;
    q += dq;
    h += dh;
  }

  float norm = 1.0 / (1.0 - pow(1.0 - stepAlpha, float(steps)));
  vec3 col = (under * acc + (top - under) * accH) * norm;
  return vec4(col, min(acc * norm, 1.0));
}

// returns straight (not premultiplied) alpha
vec4 renderBlockClouds(vec3 vDir, highp vec2 camPos, highp float t, float rain, vec3 horizonCol, vec3 zenithCol) {
  if (vDir.y < 0.03) return vec4_splat(0.0);

  float dim = 1.0 - 0.7 * rain;
  vec3 under = 1.5 * (horizonCol + 0.25 * zenithCol);
  vec3 top = mix(under, 1.5 * zenithCol, 0.3);
  under *= dim;
  top *= dim;
  float cover = NL_CLOUD4_COVER - 0.2 * rain;

  vec4 col = blockCloudLayer(vDir, camPos, t, NL_CLOUD4_HEIGHT, NL_CLOUD4_THICKNESS, NL_CLOUD4_STEPS, 0.34, NL_CLOUD4_SPEED, vec2_splat(0.0), cover, under, top);
  col *= smoothstep(0.03, 0.30, vDir.y) * NL_CLOUD4_OPACITY;

  #ifdef NL_CLOUD4_LAYER2
    // skip the high layer where the low one already covers it
    if (col.a < 0.96) {
      vec4 high = blockCloudLayer(vDir, camPos, t, NL_CLOUD4_LAYER2_HEIGHT, NL_CLOUD4_LAYER2_THICKNESS, NL_CLOUD4_LAYER2_STEPS, 0.56, NL_CLOUD4_LAYER2_SPEED, vec2(91.0, 53.0), cover, mix(under, top, 0.4), top);
      high *= smoothstep(0.08, 0.40, vDir.y) * NL_CLOUD4_LAYER2_OPACITY;
      col += high * (1.0 - col.a); // low layer stays in front
    }
  #endif

  col.rgb /= max(col.a, 0.0001);
  return col;
}
#endif

#define NL_CLOUD_PARAMS(x) NL_CLOUD2##x##STEPS, NL_CLOUD2##x##THICKNESS, NL_CLOUD2##x##RAIN_THICKNESS, NL_CLOUD2##x##VELOCITY, NL_CLOUD2##x##SCALE, NL_CLOUD2##x##DENSITY, NL_CLOUD2##x##SHAPE

void main() {
  vec4 color = v_color0;

  #if NL_CLOUD_TYPE >= 2
    vec3 vDir = normalize(v_color0.xyz);
    vec3 cloudPos = v_color0.xyz;
    cloudPos.xz += CameraPosition.xz;

    #if NL_CLOUD_TYPE == 2
      color = renderCloudsRounded(vDir, cloudPos, v_color1.w, v_color2.w, v_color2.rgb, v_color1.rgb, NL_CLOUD_PARAMS(_));

      #ifdef NL_CLOUD2_LAYER2
        vec2 parallax = vDir.xz / abs(vDir.y) * NL_CLOUD2_LAYER2_OFFSET;
        vec3 offsetPos = cloudPos;
        offsetPos.xz += parallax;
        vec4 color2 = renderCloudsRounded(vDir, offsetPos, v_color1.a, v_color2.a*2.0, v_color2.rgb, v_color1.rgb, NL_CLOUD_PARAMS(_LAYER2_));
        color = mix(color2, color, 0.2 + 0.8*color.a);
      #endif

      #ifdef NL_AURORA
        color += renderAurora(cloudPos, v_color2.a, v_color1.a, v_dayFactor)*(1.0-0.95*color.a);
      #endif

      color.a *= v_color0.a;
    #elif NL_CLOUD_TYPE == 4
      color = renderBlockClouds(vDir, CameraPosition.xz, v_color2.w, v_color1.w, v_color2.rgb, v_color1.rgb);

      // sun glow on clouds (softSunGlow is in sky.h)
      nl_environment env;
      env.end = false;
      env.nether = false;
      env.underwater = false;
      env.rainFactor = v_color1.w;
      env.dayFactor = v_dayFactor;
      env.fogCol = vec3_splat(0.0);
      env.sunDir = vec3_splat(0.0);
      env.moonDir = vec3_splat(0.0);
      env = calculateSunParams(env, TimeOfDay.x);

            // 1.0 at sunrise/sunset, 0.0 around midday and midnight
      float dusk = 1.0 - smoothstep(0.1, 0.45, abs(env.dayFactor));

      vec3 glow = softSunGlow(vDir, env.sunDir, v_color1.w) * dusk;
      float warm = clamp(glow.r / 1.2, 0.0, 1.0);
      color.rgb *= mix(vec3(1.0, 1.0, 1.0), vec3(1.35, 1.15, 0.7), warm);
      color.rgb += glow * SUNGLOW_ON_CLOUDS;

      // flat light blue clouds at night
      float night = smoothstep(0.0, 0.3, -env.dayFactor);
      color.rgb = mix(color.rgb, NL_CLOUD4_NIGHT_COL * (1.0 - 0.7 * v_color1.w), night);
      // softer, warmer clouds during the day
      float dayAmt = smoothstep(0.1, 0.45, env.dayFactor);
      color.rgb *= mix(vec3(1.0, 1.0, 1.0), vec3(0.59, 0.54, 0.47), dayAmt);

      #ifdef NL_AURORA
        vec2 auroraPos = CameraPosition.xz + vDir.xz * (NL_CLOUD4_HEIGHT / max(vDir.y, 0.03));
        vec4 aurora = renderAurora(auroraPos.xyy, v_color2.w, v_color1.w, v_dayFactor);
        color += aurora * (1.0 - 0.95 * color.a) * smoothstep(0.03, 0.30, vDir.y);
      #endif
    #else
      vDir.xz *= 0.3 + v_color0.w; // height parallax

      vec2 p = (vDir.xz)/(0.015 + 0.035*abs(vDir.y));
      p += 0.035*CameraPosition.xz;

      vec4 clouds = renderClouds(p, v_color2.w, v_color1.w, v_color2.rgb, v_color1.rgb, NL_CLOUD3_SCALE, NL_CLOUD3_SPEED, NL_CLOUD3_SHADOW);
      color = clouds;

      #ifdef NL_AURORA
        p.xy *= 34.7;
        color += renderAurora(p.xyy, v_color2.w, v_color1.w, v_dayFactor)*(1.0-0.95*color.a);
      #endif

      color.a *= smoothstep(0.0, 0.7, vDir.y);
    #endif

    color.rgb = colorCorrection(color.rgb);
  #endif

  gl_FragColor = color;
}
