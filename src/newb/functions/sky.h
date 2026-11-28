#ifndef SKY_H
#define SKY_H

#include "detection.h"
#include "noise.h"

struct nl_skycolor {
  vec3 zenith;
  vec3 horizon;
  vec3 horizonEdge;
};

// rainbow spectrum
vec3 spectrum(float x) {
  vec3 s = vec3(x - 0.5, x, x + 0.5);
  s = 1.0 - smoothstep(0.0, 1.0, abs(s));
  return s * s;
}

vec3 getUnderwaterCol(vec3 FOG_COLOR) {
  return 2.0 * NL_UNDERWATER_TINT * FOG_COLOR * FOG_COLOR;
}

vec3 getEndZenithCol() {
  return NL_END_ZENITH_COL;
}

vec3 getEndHorizonCol() {
  return NL_END_HORIZON_COL;
}

nl_skycolor nlEndSkyColors(nl_environment env) {
  nl_skycolor s;
  s.zenith = getEndZenithCol();
  s.horizon = getEndHorizonCol();
  s.horizonEdge = s.horizon;
  return s;
}

nl_skycolor nlOverworldSkyColors(nl_environment env) {
  nl_skycolor s;

  float f = 1.0 + 2.0 * (1.0 - max(-env.dayFactor, 0.0));
  float nightFactor = step(env.dayFactor, 0.0);

  s.zenith = mix(NL_DAY_ZENITH_COL, NL_NIGHT_ZENITH_COL * f, nightFactor);
  s.horizon = mix(NL_DAY_HORIZON_COL, NL_NIGHT_HORIZON_COL * f, nightFactor);
  s.horizonEdge = mix(NL_DAY_EDGE_COL, NL_NIGHT_EDGE_COL * f, nightFactor);

  float dawnFactor = 1.0 - env.dayFactor * env.dayFactor;
  dawnFactor *= dawnFactor * dawnFactor;
  dawnFactor *= mix(1.0, dawnFactor * dawnFactor, nightFactor);

  s.zenith = mix(s.zenith, NL_DAWN_ZENITH_COL, dawnFactor);
  s.horizon = mix(s.horizon, NL_DAWN_HORIZON_COL, dawnFactor);
  s.horizonEdge = mix(s.horizonEdge, NL_DAWN_EDGE_COL, dawnFactor);

  float zh = dot(s.zenith, vec3_splat(0.33));
  float hh = dot(s.horizon, vec3_splat(0.33));

  float rainMix = env.rainFactor * NL_SKY_RAIN_MIX_FACTOR;

  s.zenith = mix(s.zenith, NL_RAIN_ZENITH_COL * zh, rainMix);
  s.horizon = mix(s.horizon, NL_RAIN_HORIZON_COL * hh, rainMix);
  s.horizonEdge = mix(s.horizonEdge, s.horizon, env.rainFactor);

  if (env.underwater) {
    vec3 underwaterFog = env.fogCol * env.fogCol * NL_UNDERWATER_TINT;

    s.zenith = mix(2.0 * underwaterFog, underwaterFog * zh, 0.8);
    s.horizon = mix(2.0 * underwaterFog, underwaterFog * hh, 0.8);
    s.horizonEdge = s.horizon;
  }

  return s;
}

nl_skycolor nlSkyColors(nl_environment env) {
  if (env.end) {
    return nlEndSkyColors(env);
  }

  return nlOverworldSkyColors(env);
}

vec3 renderOverworldSky(
  nl_skycolor skyCol,
  nl_environment env,
  vec3 viewDir,
  bool isSkyPlane
) {
  float avy = abs(viewDir.y);
  float mask = 0.5 + (0.5 * viewDir.y / (0.4 + avy));

  vec2 g = clamp(
    0.5 - 0.5 * vec2(
      dot(env.sunDir, viewDir),
      dot(env.moonDir, viewDir)
    ),
    0.0,
    1.0
  );

  vec2 g1 = 1.0 - mix(sqrt(g), g, env.rainFactor);
  vec2 g2 = g1 * g1;
  vec2 g4 = g2 * g2;
  vec2 g8 = g4 * g4;

  float mg8 = 0.0;

  float vh = 1.0 - viewDir.y * viewDir.y;
  float vh2 = vh * vh;

  vh2 = mix(
    vh2,
    mix(1.0, vh2 * vh2, NL_SKY_VOID_FACTOR),
    step(viewDir.y, 0.0)
  );

  vh2 = mix(vh2, 1.0, mg8);

  float vh4 = vh2 * vh2;

  float gradient1 = vh4 * vh4;
  float gradient2 = 0.8 * gradient1 + 0.2 * vh2;

  gradient1 *= gradient1;
  gradient1 = mix(gradient1 * gradient1, 1.0, mg8);
  gradient2 = mix(gradient2, 1.0, mg8);

  float dawnFactor = 1.0 - env.dayFactor * env.dayFactor;
  float df = mix(1.0, g2.x, dawnFactor * dawnFactor);

  vec3 sky = mix(
    skyCol.horizon,
    skyCol.horizonEdge,
    gradient1 * df * df
  );

  sky = mix(
    skyCol.zenith,
    sky,
    gradient2 * df
  );

  sky *= 0.5 + 0.5 * gradient2;

  sky *= (1.0 + (2.0 * mg8 + 7.0 * mg8 * mg8) * mask)
       * mix(1.0, mask, NL_SKY_VOID_DARKNESS);

  if (!isSkyPlane) {
    float source = max(0.0, (mg8 - 0.22) / 0.78);

    source *= source;
    source *= source;

    sky *= 1.0 + 15.0 * source * (1.0 - env.rainFactor);
  }

  #ifdef NL_RAINBOW
    if (!env.underwater) {
      float rainbowFade = 0.5 + 0.5 * viewDir.y;

      rainbowFade *= rainbowFade;
      rainbowFade *= mix(NL_RAINBOW_CLEAR, NL_RAINBOW_RAIN, env.rainFactor);
      rainbowFade *= 0.5 + 0.5 * env.dayFactor;

      sky += spectrum(24.2 * (0.85 - g.x))
           * rainbowFade
           * skyCol.horizon;
    }
  #endif

    if (!env.underwater && !env.nether) {
    float nightF = step(env.dayFactor, 0.0);
    float dawnF = 1.0 - env.dayFactor*env.dayFactor;
    dawnF *= dawnF*dawnF;

    vec3 ground = mix(NL_DAY_GROUND_COL, NL_NIGHT_GROUND_COL, nightF);
    ground = mix(ground, NL_DAWN_GROUND_COL, dawnF);
    ground *= 1.0 - 0.6*env.rainFactor;

    // viewDir.y is negative below the horizon
    float groundMix = smoothstep(0.0, NL_GROUND_BLEND, -viewDir.y);
    sky = mix(sky, ground, groundMix);
    }

  return sky;
}

vec3 renderEndSky(
  vec3 horizonCol,
  vec3 zenithCol,
  vec3 viewDir,
  float t
) {
  t *= 0.1;

  float a = atan2(viewDir.x, viewDir.z);

  float n1 = 0.5 + 0.5 * sin(
    3.0 * a + t + 10.0 * viewDir.x * viewDir.y
  );

  float n2 = 0.5 + 0.5 * sin(
    5.0 * a + 0.5 * t + 5.0 * n1
    + 0.1 * sin(40.0 * a - 4.0 * t)
  );

  float waves = 0.7 * n2 * n1 + 0.3 * n1;

  float grad = 0.5 + 0.5 * viewDir.y;

  float streaks = waves * (1.0 - grad * grad * grad);

  streaks += (1.0 - streaks)
           * smoothstep(1.0 - waves, -1.0, viewDir.y);

  float f = 0.3 * streaks
          + 0.7 * smoothstep(1.0, -0.5, viewDir.y);

  float h = streaks * streaks;
  float g = h * h;

  g *= g;

  vec3 sky = mix(zenithCol, horizonCol, f * f);

  sky += (
    0.1 * streaks
    + 2.0 * g * g * g
    + h * h * h
  ) * vec3(2.0, 0.5, 0.0);

  sky += 0.25 * streaks
       * spectrum(sin(2.0 * viewDir.x * viewDir.y + t));

  return sky;
}

// SUN GLOW
#define SUNGLOW_ON_CLOUDS 0.35

vec3 softSunGlow(vec3 viewDir, vec3 sunDir, float rain) {
  vec3 sunPos = vec3(-sunDir.x, sunDir.y, -sunDir.z);
  float sd = max(dot(viewDir, sunPos), 0.0);

  float vis = smoothstep(-0.15, 0.05, sunPos.y) * (1.0 - rain);
  vis *= 1.0 - 0.6 * smoothstep(0.2, 0.8, sunPos.y);

  vec3 glow = vec3(1.2, 0.45, 0.08) * pow(sd, 6.0)
            + vec3(2.5, 1.3, 0.3) * pow(sd, 48.0);

  return glow * vis;
}

// SQUARE SUN
#define SQUARE_SUN_SIZE 0.085
#define SQUARE_SUN_ROUND 0.03
#define SQUARE_SUN_SOFT 0.025

vec3 squareSun(vec3 viewDir, vec3 sunDir, float rain) {
  vec3 s = vec3(-sunDir.x, sunDir.y, -sunDir.z);
  float facing = dot(viewDir, s);

  if (facing <= 0.0) {
    return vec3(0.0);
  }

  vec3 right = normalize(vec3(s.z, 0.0, -s.x));
  vec3 up = cross(s, right);

  vec2 uv = vec2(
    dot(viewDir, right),
    dot(viewDir, up)
  ) / facing;

  vec2 q = abs(uv) - (SQUARE_SUN_SIZE - SQUARE_SUN_ROUND);

  float d = length(max(q, 0.0))
          + min(max(q.x, q.y), 0.0)
          - SQUARE_SUN_ROUND;

  float body = 1.0 - smoothstep(
    -SQUARE_SUN_SOFT,
    SQUARE_SUN_SOFT,
    d
  );

  float edge = exp(-14.0 * max(d, 0.0));

  float high = smoothstep(0.1, 0.4, s.y);  // 0 at sunset, 1 during the day
  vec3 bodyCol = mix(vec3(5.0, 2.8, 0.7), vec3(8.0, 6.5, 4.5), high);
  vec3 edgeCol = mix(vec3(0.8, 0.35, 0.05), vec3(1.2, 0.8, 0.55), high);
  vec3 col = bodyCol * body + edgeCol * edge;

  return col * smoothstep(-0.1, 0.02, s.y) * (1.0 - rain);
}

// SQUARE MOON
#define SQUARE_MOON_SIZE 0.07

vec3 squareMoon(vec3 viewDir, vec3 moonDir, float rain) {
  vec3 m = vec3(-moonDir.x, moonDir.y, -moonDir.z);
  float facing = dot(viewDir, m);

  if (facing <= 0.0) {
    return vec3(0.0);
  }

  vec3 right = normalize(vec3(m.z, 0.0, -m.x));
  vec3 up = cross(m, right);

  vec2 uv = vec2(
    dot(viewDir, right),
    dot(viewDir, up)
  ) / facing;

  vec2 q = abs(uv) - (SQUARE_MOON_SIZE - 0.025);

  float d = length(max(q, 0.0))
          + min(max(q.x, q.y), 0.0)
          - 0.025;

  float body = 1.0 - smoothstep(-0.02, 0.02, d);
  float edge = exp(-16.0 * max(d, 0.0));
  float halo = pow(facing, 24.0);

  vec3 col = vec3(8.0, 9.0, 10.0) * body
           + vec3(0.5, 0.9, 1.8) * edge
           + vec3(0.08, 0.2, 0.5) * halo;

  return col * smoothstep(-0.1, 0.02, m.y) * (1.0 - rain);
}

#define STAR_GRID 28.0      // higher = more, smaller stars
#define STAR_AMOUNT 0.06    // fraction of cells with a star
#define STAR_BRIGHTNESS 1.0

float starHash(vec2 p) {
  vec3 p3 = fract(vec3(p.x, p.y, p.x) * 0.1031);
  p3 += dot(p3, p3.yzx + 33.33);
  return fract((p3.x + p3.y) * p3.z);
}

vec3 squareStars(vec3 viewDir, float dayFactor, float rain, float t) {
  float vis = smoothstep(0.0, 0.3, -dayFactor) * (1.0 - rain) * smoothstep(0.05, 0.3, viewDir.y);
  if (vis <= 0.0) return vec3(0.0, 0.0, 0.0);

  // project onto a cube so stars stay square everywhere
  vec3 a = abs(viewDir);
  vec2 uv;
  float face;
  if (a.y >= a.x && a.y >= a.z) { uv = viewDir.xz / a.y; face = 0.0; }
  else if (a.x >= a.z) { uv = viewDir.zy / a.x; face = viewDir.x > 0.0 ? 1.0 : 2.0; }
  else { uv = viewDir.xy / a.z; face = viewDir.z > 0.0 ? 3.0 : 4.0; }

  uv *= STAR_GRID;
  vec2 cell = floor(uv);
  vec2 id = cell + face * vec2(71.0, 113.0);
  float r = starHash(id);
  if (r > STAR_AMOUNT) return vec3(0.0, 0.0, 0.0);

  // random position, kept away from the cell border so the glow isn't cut
  vec2 pos = 0.35 + 0.3 * vec2(starHash(id + 19.0), starHash(id + 47.0));
  vec2 p = abs(fract(uv) - pos);
  float d = max(p.x, p.y);

  float k = r / STAR_AMOUNT;               // random 0..1 per star
  float size = 0.07 + 0.07 * k * k;
  float body = 1.0 - smoothstep(size - 0.025, size + 0.025, d);
  float glow = exp(-9.0 * d) * (1.0 - smoothstep(0.2, 0.35, d));
  float twinkle = 0.75 + 0.25 * sin(t * (1.0 + 2.0 * k) + 40.0 * k);

  vec3 col = vec3(3.0, 3.4, 4.0) * body + vec3(0.9, 1.3, 2.4) * glow;
  return col * twinkle * vis * (0.4 + 0.6 * starHash(id + 83.0)) * STAR_BRIGHTNESS;
}

// MAIN SKY RENDERER
vec3 nlRenderSky(
  nl_skycolor skycol,
  nl_environment env,
  vec3 viewDir,
  float t,
  bool isSkyPlane
) {
  vec3 sky;
  viewDir.y = -viewDir.y;

  if (env.end) {
    sky = renderEndSky(skycol.horizon, skycol.zenith, viewDir, t);
  } else {
    sky = renderOverworldSky(skycol, env, viewDir, isSkyPlane);

    if (!env.underwater && !env.nether) {
      vec3 worldDir = vec3(-viewDir.x, viewDir.y, -viewDir.z);

      float aboveGround = smoothstep(-0.25, 0.0, worldDir.y);  // fade glow below horizon
      sky += softSunGlow(worldDir, env.sunDir, env.rainFactor) * aboveGround;
      sky += squareSun(worldDir, env.sunDir, env.rainFactor);
      sky += squareMoon(worldDir, env.moonDir, env.rainFactor);
    }

    #ifdef NL_UNDERWATER_STREAKS
    #endif
  }

  return sky;
}

// SHOOTING STAR
vec3 nlRenderShootingStar(vec3 viewDir, vec3 FOG_COLOR, float t) {
  float h = t / (NL_SHOOTING_STAR_DELAY + NL_SHOOTING_STAR_PERIOD);
  float h0 = floor(h);

  t = (NL_SHOOTING_STAR_DELAY + NL_SHOOTING_STAR_PERIOD) * (h - h0);
  t = min(t / NL_SHOOTING_STAR_PERIOD, 1.0);

  float t0 = t * t;
  float t1 = 1.0 - t0;

  t1 *= t1;
  t1 *= t1;
  t1 *= t1;

  float r = fract(sin(h0) * 43758.545313);
  float a = 6.2831 * r;
  float cosa = cos(a);
  float sina = sin(a);

  vec2 uv = viewDir.xz * (6.0 + 4.0 * r);

  uv = vec2(
    cosa * uv.x + sina * uv.y,
    -sina * uv.x + cosa * uv.y
  );

  uv.x += t1 - t;
  uv.x -= 2.0 * r + 3.5;
  uv.y += viewDir.y * 3.0;

  float g = 1.0 - min(abs(uv.x - 0.95) * 20.0, 1.0);
  float s = 1.0 - min(abs(8.0 * uv.y), 1.0);

  s *= s * s * smoothstep(-1.0 + 1.96 * t1, 0.98 - t, uv.x);
  s *= s * s * smoothstep(1.0, 0.98 - t0, uv.x);
  s *= 1.0 - t1;
  s *= 1.0 - t0;
  s *= 0.7 + 16.0 * g * g;

  s *= max(1.0 - FOG_COLOR.r - FOG_COLOR.g - FOG_COLOR.b, 0.0);

  return s * vec3(0.8, 0.9, 1.0);
}

// GALAXY STARS
vec3 nlRenderGalaxy(vec3 vdir, vec3 fogColor, nl_environment env, float t) {
  if (env.underwater) {
    return vec3_splat(0.0);
  }

  t *= NL_GALAXY_SPEED;

  float cosb = sin(0.2 * t);
  float sinb = cos(0.2 * t);

  vdir.xy = mul(
    mat2(cosb, sinb, -sinb, cosb),
    vdir.xy
  );

  float n0 = 0.5 + 0.5
    * sin(5.0 * vdir.x)
    * sin(5.0 * vdir.y - 0.5 * t)
    * sin(5.0 * vdir.z + 0.5 * t);

  float n1 = noise3D(15.0 * vdir + sin(0.85 * t + 1.3));
  float n2 = noise3D(50.0 * vdir + 1.0 * n1 + sin(0.7 * t + 1.0));
  float n3 = noise3D(200.0 * vdir - 10.0 * sin(0.4 * t + 0.500));

  n3 = smoothstep(0.04, 0.3, n3 + 0.02 * n2);

  float gd = vdir.x + 0.1 * vdir.y + 0.1 * sin(10.0 * vdir.z + 0.2 * t);
  float st = n1 * n2 * n3 * n3 * (1.0 + 70.0 * gd * gd);

  st = (1.0 - st) / (1.0 + 400.0 * st);

  vec3 stars = (
    0.8 + 0.2 * sin(
      vec3(8.0, 6.0, 10.0) * (2.0 * n1 + 0.8 * n2)
      + vec3(0.0, 0.4, 0.82)
    )
  ) * st;

  float gfmask = abs(vdir.x) - 0.15 * n1 + 0.04 * n2 + 0.25 * n0;

  float gf = 1.0 - (
    vdir.x * vdir.x + 0.03 * n1 + 0.2 * n0
  );

  gf *= gf;
  gf *= gf * gf;
  gf *= 1.0 - 0.3 * smoothstep(0.2, 0.3, gfmask);
  gf *= 1.0 - 0.2 * smoothstep(0.3, 0.4, gfmask);
  gf *= 1.0 - 0.1 * smoothstep(0.2, 0.1, gfmask);

  vec3 gfcol = normalize(vec3(
    n0,
    cos(2.0 * vdir.y),
    sin(vdir.x + n0)
  ));

  stars += (0.4 * gf + 0.012) * mix(
    vec3(0.5, 0.5, 0.5),
    gfcol * gfcol,
    NL_GALAXY_VIBRANCE
  );

  stars *= mix(1.0, NL_GALAXY_DAY_VISIBILITY, env.dayFactor);

  return stars * (1.0 - env.rainFactor);
}

#endif
