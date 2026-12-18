#version 460
// The PsyCross vertex shader (GTE_VERTEX_SHADER in PsyX_render.cpp) for deko3d: built by uam into psx_vsh.dksh.
// Without PGXP: the position times the vertex depth w (the "wobble fix"; w = 0 means 1)
// Вершинний шейдер PsyCross (GTE_VERTEX_SHADER у PsyX_render.cpp) для deko3d: uam збирає його в psx_vsh.dksh.
// Без PGXP: позиція, помножена на глибину вершини w («виправлення хитання»; w = 0 означає 1)

layout(location = 0) in vec4 a_position;	// x, y, page, clut
layout(location = 1) in float a_zw;			// w
layout(location = 2) in vec4 a_texcoord;	// u, v, colour multiplier, dither
layout(location = 3) in vec4 a_color;
layout(location = 4) in vec4 a_extra;		// texcoord.xy offset, unused.xy

layout(location = 0) out vec4 v_texcoord;
layout(location = 1) out vec4 v_color;
layout(location = 2) out vec4 v_page_clut;
layout(location = 3) out float v_z;

layout(std140, binding = 0) uniform Uniforms
{
	mat4 Projection;
	vec2 texelSize;
	ivec4 texWindow;
	int bilinearFilter;
} u;

const vec2 c_UVFudge = vec2(0.00025, 0.00025);

void main()
{
	v_texcoord = a_texcoord;
	v_texcoord.xy += a_extra.xy * 0.5;
	v_color = a_color;
	v_color.xyz *= a_texcoord.z;
	v_page_clut.x = fract(a_position.z / 16.0) * 1024.0;
	v_page_clut.y = floor(a_position.z / 16.0) * 256.0;
	v_page_clut.z = fract(a_position.w / 64.0);
	v_page_clut.w = floor(a_position.w / 64.0) / 512.0;
	v_page_clut.xy += c_UVFudge;
	v_page_clut.zw += c_UVFudge;
	gl_Position = u.Projection * vec4(a_position.xy, 0.0, 1.0) * (a_zw != 0.0 ? a_zw : 1.0);
	v_z = (gl_Position.z - 40.0) * 0.005;
}
