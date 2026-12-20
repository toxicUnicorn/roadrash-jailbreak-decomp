#version 460
// The triangle that covers the whole target, for the effects over the finished scene (post_fsh.glsl.in)
// Трикутник, що вкриває всю ціль, для ефектів над готовою сценою (post_fsh.glsl.in)

layout(location = 0) out vec2 v_uv;

void main()
{
	vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
	v_uv = vec2(p.x + 1.0, 1.0 - p.y) * 0.5;	// the top row is the first one / верхній рядок — перший
	gl_Position = vec4(p, 0.0, 1.0);
}
