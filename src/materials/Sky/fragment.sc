#ifndef INSTANCING
  $input v_worldPos, v_underwaterRainTimeDay
#endif

#include <bgfx_shader.sh>

#ifndef INSTANCING
  #include <newb/main.sh>
  uniform vec4 TimeOfDay;
  uniform vec4 FogColor;
  uniform vec4 FogAndDistanceControl;
#endif

void main() {
  #ifndef INSTANCING
    vec3 viewDir = normalize(v_worldPos);

    nl_environment env;
    env.end = false;
    env.nether = false;
    env.underwater = v_underwaterRainTimeDay.x > 0.5;
    env.rainFactor = v_underwaterRainTimeDay.y;
    env.dayFactor = v_underwaterRainTimeDay.w;
    env.fogCol = FogColor.rgb;
    env = calculateSunParams(env, TimeOfDay.x);

    nl_skycolor skycol = nlOverworldSkyColors(env);

    vec3 skyColor = nlRenderSky(skycol, env, -viewDir, v_underwaterRainTimeDay.z, true);
    #ifdef NL_SHOOTING_STAR
      skyColor += NL_SHOOTING_STAR*nlRenderShootingStar(viewDir, env.fogCol, v_underwaterRainTimeDay.z);
    #endif
    #ifdef NL_GALAXY_STARS
      skyColor += NL_GALAXY_STARS*nlRenderGalaxy(viewDir, env.fogCol, env, v_underwaterRainTimeDay.z);
    #endif

    // wide pale peach glow around the daytime sun
    vec3 sunPosDay = vec3(-env.sunDir.x, env.sunDir.y, -env.sunDir.z);
    float sunDot = max(dot(viewDir, sunPosDay), 0.0);
    float dayVis = smoothstep(0.1, 0.4, sunPosDay.y) * (1.0 - env.rainFactor);

    float peachAmt = (0.55 * pow(sunDot, 6.0) + 0.4 * pow(sunDot, 32.0)) * dayVis;
    if (env.underwater) peachAmt = 0.0;

    skyColor = mix(skyColor, vec3(3.4, 2.3, 2.1), peachAmt);

    if (!env.underwater) {
      skyColor += squareSun(viewDir, env.sunDir, env.rainFactor);
      skyColor += squareMoon(viewDir, env.moonDir, env.rainFactor);
      skyColor += squareStars(viewDir, env.dayFactor, env.rainFactor, v_underwaterRainTimeDay.z);
    }

    skyColor = colorCorrection(skyColor);

    gl_FragColor = vec4(skyColor, 1.0);
  #else
    gl_FragColor = vec4(0.0, 0.0, 0.0, 0.0);
  #endif
}
