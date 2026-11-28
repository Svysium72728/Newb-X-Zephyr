$input v_color0, v_color1, v_fog, v_refl, v_texcoord0, v_lightmapUV, v_extra, v_wpos, v_cpos

#include <bgfx_shader.sh>
#include <newb/main.sh>

SAMPLER2D_AUTOREG(s_MatTexture);
SAMPLER2D_AUTOREG(s_SeasonsTexture);
SAMPLER2D_AUTOREG(s_LightMapTexture);
uniform vec4 CameraPosition;
uniform vec4 ViewPositionAndTime;

void main() {
  #if defined(DEPTH_ONLY_OPAQUE) || defined(DEPTH_ONLY) || defined(INSTANCING)
    gl_FragColor = vec4(1.0,1.0,1.0,1.0);
    return;
  #endif

  vec4 diffuse = texture2D(s_MatTexture, v_texcoord0);
  vec4 color = v_color0;

  #ifdef ALPHA_TEST
    if (diffuse.a < 0.6) {
      discard;
    }
  #endif

  #if defined(SEASONS) && (defined(OPAQUE) || defined(ALPHA_TEST))
    diffuse.rgb *= mix(vec3(1.0,1.0,1.0), texture2D(s_SeasonsTexture, v_color1.xy).rgb * 2.0, v_color1.z);
  #endif

  vec3 glow = nlGlow(s_MatTexture, v_texcoord0, v_extra.a);

  diffuse.rgb *= diffuse.rgb;

  #if defined(TRANSPARENT) && !(defined(SEASONS) || defined(RENDER_AS_BILLBOARDS))
    if (v_extra.b > 0.9) {
      diffuse.rgb = vec3_splat(1.0 - NL_WATER_TEX_OPACITY*(1.0 - diffuse.b*1.8));
      diffuse.a = color.a;
    }
  #else
    diffuse.a = 1.0;
  #endif

  diffuse.rgb *= color.rgb;
  diffuse.rgb += glow;

  // water foam
  float wcPos = v_wpos.y + CameraPosition.y;
  float dy_w = abs(dFdy(v_wpos.y));
  vec3 vdir = normalize(-v_wpos);

  bool isOneBlockUnderwater = ((wcPos <= 62.89 && wcPos > 62.0) || (wcPos <= -60.11 && wcPos > -61.0))
    && v_extra.b < 0.9
    && dy_w >= 0.0002
    && v_lightmapUV.y >= 0.85 && v_lightmapUV.y <= 0.927
    && vdir.y > 0.02;  // only when looking from above

  if (isOneBlockUnderwater) {
    float d = 0.865;
    float bpy = fract(v_cpos.y);

    vec2 offset = (d - bpy) * vdir.xz / vdir.y;
    vec2 st = v_cpos.xz + offset;

    float fade = 1.0 - clamp((d - bpy) / vdir.y, 0.0, 1.0);

    float t = 0.3 * ViewPositionAndTime.w;
    float n = sin(st.x + 3.0*sin(0.5*st.y) + t) * sin(st.y + 3.0*sin(0.5*st.x) - t);
    n = 0.5 + 0.5 * sin(st.x + 2.0*n + 0.2*t) * sin(st.y - 4.0*n + 0.1*t);
    fade = pow(fade, 1.0 + 4.0 * n);

    float foam = fract(238.084 * sin(dot(floor(16.0 * st), vec2(1.32, 141.3))));
    foam *= fade;
    foam = mix(foam, 1.0, fade * fade * fade);

    // dim the foam with the scene light so it doesn't glow at night
    float foamLight = clamp(dot(color.rgb, vec3(0.33, 0.33, 0.33)), 0.0, 1.0);
    diffuse.rgb = mix(diffuse.rgb, vec3(1.0, 1.0, 1.3) * 3.0 * foamLight, foam);
  }

  if (v_extra.b > 0.9) {
    diffuse.rgb += v_refl.rgb*v_refl.a;
  } else if (v_refl.a > 0.0) {
    // reflective effect - only on xz plane
    float dy = abs(dFdy(v_extra.g));
    if (dy < 0.0002) {
      float mask = v_refl.a*(clamp(v_extra.r*10.0,8.2,8.8)-7.8);
      diffuse.rgb *= 1.0 - 0.6*mask;
      diffuse.rgb += v_refl.rgb*mask;
    }
  }

  diffuse.rgb = mix(diffuse.rgb, v_fog.rgb, v_fog.a);

  diffuse.rgb = colorCorrection(diffuse.rgb);

  gl_FragColor = diffuse;
}
