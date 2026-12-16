/*[EXTRA_CODE_HERE]*/

in vec2 vary_texcoord0;
out vec4 frag_color;

uniform sampler2D currentColorTex;
uniform sampler2D previousColorTex;
uniform sampler2D velocityTex;

// The T2x variant links SMAA.glsl with SMAA_REPROJECTION enabled.
vec4 SMAAResolvePS(vec2 texcoord, sampler2D currentColor,
                   sampler2D previousColor, sampler2D velocity);

void main()
{
    frag_color = SMAAResolvePS(vary_texcoord0, currentColorTex, previousColorTex, velocityTex);
}
