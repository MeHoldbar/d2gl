/*
	D2GL: Diablo 2 LoD Glide/DDraw to OpenGL Wrapper.
	Copyright (C) 2023  Bayaraa

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

#ifdef VERTEX

layout(location = 0) in vec2 Position;
layout(location = 1) in vec2 TexCoord;
layout(location = 2) in vec4 Color1;
layout(location = 3) in vec4 Color2;
layout(location = 4) in ivec2 TexIds;
layout(location = 5) in uvec4 Flags;
layout(location = 6) in vec2 Extra;

uniform mat4 u_MVP;

out vec4 v_Position;
out vec2 v_TexCoord;
out vec4 v_Color1;
out vec4 v_Color2;
flat out ivec2 v_TexIds;
flat out uvec4 v_Flags;
out vec2 v_Extra;

void main()
{
	v_Position = u_MVP * vec4(Position, 0.0, 1.0);
	gl_Position = v_Position;
	v_TexCoord = TexCoord;
	v_Color1 = Color1.abgr;
	v_Color2 = Color2.abgr;
	v_TexIds = TexIds;
	v_Flags = Flags;
	v_Extra = Extra;
}

// =============================================================
#elif FRAGMENT

layout(location = 0) out vec4 FragColor;

uniform sampler2D u_MapTexture;
uniform sampler2DArray u_CursorTexture;
uniform sampler2DArray u_FontTexture;
uniform sampler2DArray u_ItemTexture;
uniform sampler2D u_MaskTexture;

in vec4 v_Position;
in vec2 v_TexCoord;
in vec4 v_Color1;
in vec4 v_Color2;
flat in ivec2 v_TexIds;
flat in uvec4 v_Flags;
in vec2 v_Extra;

uniform vec2 u_Scale;
uniform vec4 u_TextMask;
uniform vec4 u_Viewport;
uniform bool u_IsMasking = false;
uniform bool u_IsGlide = true;

float msdf(vec3 rgb, float smoothess, float weight)
{
	float msd = max(min(rgb.r, rgb.g), min(max(rgb.r, rgb.g), rgb.b));
	float screen_px_dist = max(smoothess, 1.0) * (msd - (1.0 - 0.5 * weight));
	return clamp(screen_px_dist + 0.5, 0.0, 1.0);
}

vec3 greyscale(vec3 color, float str)
{
    float g = dot(color, vec3(0.299, 0.587, 0.114));
    return mix(color, vec3(g), str);
}

float seg(vec2 p, vec2 a, vec2 b) {
vec2 d = b - a;
return length(p - a - d * clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0));
}
float arc(vec2 p, vec2 c, float r, float m, float h) {
vec2 q = p - c;
float a = abs(mod(atan(q.y, q.x) - m + 3.14159, 6.28318) - 3.14159);
return a < h ? abs(length(q) - r) : length(length(q) * vec2(cos(a), sin(a)) - r * vec2(cos(h), sin(h)));
}
float digit(vec2 p, int n) {
if (n == 1) return min(seg(p, vec2(10.6, 5.7), vec2(10.6, 14.3)), seg(p, vec2(10.6, 5.7), vec2(8.2, 7.5)));
if (n == 2) return min(min(arc(p, vec2(10.0, 8.3), 2.6, -1.134, 1.745), seg(p, vec2(12.13, 9.79), vec2(7.5, 14.3))), seg(p, vec2(7.5, 14.3), vec2(12.7, 14.3)));
if (n == 3) return min(arc(p, vec2(9.8, 7.85), 2.15, -0.48, 2.05), arc(p, vec2(9.8, 12.15), 2.15, 0.48, 2.05));
if (n == 4) return min(min(seg(p, vec2(11.3, 14.3), vec2(11.3, 5.7)), seg(p, vec2(11.3, 5.7), vec2(6.9, 11.9))), seg(p, vec2(6.9, 11.9), vec2(13.2, 11.9)));
if (n == 5) return min(min(seg(p, vec2(12.3, 5.7), vec2(8.4, 5.7)), seg(p, vec2(8.4, 5.7), vec2(7.96, 9.53))), arc(p, vec2(9.7, 11.6), 2.7, 0.131, 2.4));
return min(abs(length(p - vec2(10.0, 11.7)) - 2.6), seg(p, vec2(7.6, 10.7), vec2(10.9, 5.7)));
}

void main()
{
	switch(v_Flags.x) {
		case 1u: FragColor = texture(u_CursorTexture, vec3(v_TexCoord, v_TexIds.x)) * v_Color1; break;
		case 2u: FragColor = v_Color1; break;
		case 3u: {
			vec4 color = texture(u_FontTexture, vec3(v_TexCoord, v_TexIds.x));
			if(v_Flags.y > 0u) {
				float mlt = v_Flags.y == 1u ? 1.0 : 0.5;
				FragColor = vec4((v_Color1.r + v_Color1.g + v_Color1.b) < 0.1 ? 0.8 : 0.0);
				FragColor.a = (color.a < 0.26 ? 0.0 : smoothstep(0.0, 1.0, color.a)) * mlt * v_Extra.x;
			} else {
				if (v_Flags.w == 1u) {
					float opacity1 = msdf(color.rgb, v_Extra.x, v_Extra.y + 0.02);
					float opacity2 = msdf(color.rgb, v_Extra.x, 1.01);
					FragColor = vec4(mix(v_Color2.rgb, v_Color1.rgb, opacity2), v_Color1.a * opacity1);
				} else {
					float scale = smoothstep(1.5, 1.0, u_Scale.x);
					float opacity = msdf(color.rgb, v_Extra.x / (1.0 + scale), v_Extra.y);
					FragColor = vec4(v_Color1.rgb, v_Color1.a * opacity * (1.0 + 0.20 * scale));
				}
			}
			if (u_IsMasking && v_Flags.z == 0u) {
				if (u_TextMask.x < v_Position.x && u_TextMask.z > v_Position.x && u_TextMask.y > v_Position.y && u_TextMask.w < v_Position.y)
					FragColor.a = 0.0;
				else
					FragColor.a *= 0.7;
			} else {
				FragColor.a *= v_Color2.a;
			}
		}
		break;
		case 4u: FragColor = vec4(0.0); break;
		case 5u:
			FragColor = texture(u_MapTexture, v_TexCoord);
			FragColor.rgb = greyscale(FragColor.rgb, 0.2);
			if (v_Flags.z > 0u)
				FragColor.a *= (float(v_Flags.z) * 0.01);
		break;
		case 6u:
			FragColor = v_Color1;
			float alpha = (v_TexCoord.x < 0.5) ? smoothstep(0.0, v_Extra.x, v_TexCoord.x) : smoothstep(1.0, v_Extra.y, v_TexCoord.x);
			if (v_Flags.w == 1u)
				alpha *= (v_TexCoord.y < 0.5) ? smoothstep(0.0, 0.3, v_TexCoord.y) : smoothstep(1.0, 0.7, v_TexCoord.y);
			FragColor.a *= alpha;
		break;
		case 7u:
			FragColor.rgb = v_Color2.rgb * (smoothstep(0.0, 2.0, v_TexCoord.y) / 1.4);
			FragColor.a = v_Color1.a;
		break;
		case 8u: {
			float radius = length(v_TexCoord - 0.5) * 2.0;
			float edge = fwidth(radius) * 1.2;
			FragColor = v_Color1;
			FragColor.a *= smoothstep(1.0, 1.0 - edge, radius) * smoothstep(v_Extra.x - edge, v_Extra.x, radius);
		}
		break;
		case 9u: {
			vec2 p = v_TexCoord * vec2(16.0, 20.0);
			float aa = 0.75 * length(fwidth(p));
			float body = length(p - vec2(8.0, 12.6)) - 5.9;
			vec2 n = abs(p - vec2(8.0, 5.6)) - vec2(1.9, 2.4);
			float glass = min(body, max(n.x, n.y));
			vec2 k = abs(p - vec2(8.0, 2.2)) - vec2(2.9, 1.5);
			float cork = max(k.x, k.y);
			float surface = mix(18.2, 7.2, v_Extra.x);
			vec3 inside = mix(vec3(0.08, 0.07, 0.06), v_Color1.rgb, smoothstep(surface - aa * 0.5, surface + aa * 0.5, p.y));
			float shine = smoothstep(aa, 0.0, abs(length(p - vec2(8.0, 12.6)) - 3.6) - 0.5) * step(p.x, 7.0) * step(p.y, 11.6);
			inside = mix(inside, vec3(1.0), shine * 0.8);
			vec3 color = mix(inside, vec3(0.96, 0.94, 0.89), smoothstep(-1.3 - aa * 0.5, -1.3 + aa * 0.5, glass));
			color = mix(color, vec3(0.73, 0.54, 0.33), smoothstep(aa * 0.5, -aa * 0.5, cork));
			FragColor = vec4(color, v_Color1.a * smoothstep(aa * 0.5, -aa * 0.5, min(glass, cork)));
		}
		break;
		case 10u: {
			vec2 p = v_TexCoord * 20.0;
			float aa = 0.75 * length(fwidth(p));
			vec2 q = p - vec2(10.0);
			float r = length(q);
			vec3 color = mix(vec3(0.07, 0.043, 0.016), vec3(0.85, 0.627, 0.29), smoothstep(aa * 0.5, -aa * 0.5, abs(r - 8.1) - 1.0));
			color = mix(color, vec3(0.14, 0.08, 0.02), smoothstep(-aa * 0.5, aa * 0.5, r - 9.1));
			vec3 fill = v_Color1.rgb;
			float shape;
			if (v_Extra.x > 0.5) {
			vec2 e = vec2(abs(q.x), p.y);
			shape = min((length((p - vec2(10.0, 9.0)) / vec2(4.9, 4.4)) - 1.0) * 4.4, max(e.x - 3.0, abs(p.y - 12.6) - 2.2));
			float hole = min(length(e - vec2(2.0, 9.6)) - 1.45, max(abs(p.y - 12.1) - 0.8, e.x - (p.y - 11.2) * 0.5));
			fill = mix(fill, vec3(0.07, 0.043, 0.016), smoothstep(aa * 0.5, -aa * 0.5, hole));
			} else {
			vec2 a = abs(q);
			shape = max(max(a.x, a.y) - 5.6, (a.x + a.y - 8.0) * 0.7071);
			float light = max(p.x - 12.4 + 0.14 * (p.y - 4.4), p.y - 8.0 - 0.81 * max(0.0, 8.1 - p.x));
			float dark = 12.0 + 0.13 * max(0.0, a.x - 2.5) - p.y;
			fill = mix(fill, mix(v_Color1.rgb, vec3(1.0), 0.52), smoothstep(aa * 0.5, -aa * 0.5, light));
			fill = mix(fill, v_Color1.rgb * 0.55, smoothstep(aa * 0.5, -aa * 0.5, dark));
		}
			color = mix(color, fill, smoothstep(aa * 0.5, -aa * 0.5, shape));
			FragColor = vec4(color, v_Color1.a * smoothstep(aa * 0.5, -aa * 0.5, r - 9.6));
		}
		break;
		case 11u: {
			vec2 p = v_TexCoord * 20.0;
			float aa = 0.75 * length(fwidth(p));
			vec2 q = vec2(abs(p.x - 10.0), p.y - 4.5);
			vec2 s = vec2(0.7071);
			float upper = length(q - s * clamp(dot(q, s), 0.0, 8.485));
			q.y -= 6.0;
			float lower = length(q - s * clamp(dot(q, s), 0.0, 8.485));
			FragColor = vec4(v_Color1.rgb, v_Color1.a * smoothstep(aa * 0.5, -aa * 0.5, min(upper, lower) - 1.4));
		}
		break;
		case 12u: {
		vec2 p = v_TexCoord * 20.0;
		float aa = 0.75 * length(fwidth(p));
		FragColor = vec4(v_Color1.rgb, v_Color1.a * smoothstep(aa * 0.5, -aa * 0.5, digit(p, int(v_Extra.x + 0.5)) - 1.1));
		}
		break;
		case 13u: FragColor = texture(u_ItemTexture, vec3(v_TexCoord, v_TexIds.x)) * v_Color1; break;
	}

	if (v_Flags.x != 3u) {
		float border = 1.00001;
		vec2 size = vec2(border / u_Scale.x / v_Extra.x, border / u_Scale.y / v_Extra.y);
		vec2 size2 = size * 2.0, size3 = size * 3.0;
		switch (v_Flags.y) {
			case 1u:
				if(v_TexCoord.x < size.x || v_TexCoord.x > 1.0 - size.x || v_TexCoord.y < size.y || v_TexCoord.y > 1.0 - size.y)
					FragColor = v_Color2;
			case 2u:
				if ((v_TexCoord.x > size2.x && v_TexCoord.x < size3.x) || (v_TexCoord.x < 1.0 - size2.x && v_TexCoord.x > 1.0 - size3.x) ||
					(v_TexCoord.y > size2.y && v_TexCoord.y < size3.y) || (v_TexCoord.y < 1.0 - size2.y && v_TexCoord.y > 1.0 - size3.y))
					FragColor = v_Color2;
			break;
			case 3u:
				if(v_TexCoord.x < size3.x || v_TexCoord.x >= 1.0 - size3.x || v_TexCoord.y < size3.y || v_TexCoord.y >= 1.0 - size3.y)
					FragColor = v_Color1;
				if(v_TexCoord.x < size.x || v_TexCoord.x >= 1.0 - size.x || v_TexCoord.y < size.y || v_TexCoord.y >= 1.0 - size.y)
					FragColor = v_Color2;
				if ((v_TexCoord.x >= size2.x && v_TexCoord.x < size3.x) || (v_TexCoord.x < 1.0 - size2.x && v_TexCoord.x >= 1.0 - size3.x) ||
					(v_TexCoord.y >= size2.y && v_TexCoord.y < size3.y) || (v_TexCoord.y < 1.0 - size2.y && v_TexCoord.y >= 1.0 - size3.y))
					FragColor = v_Color2;
			break;
			case 4u:
				if(v_TexCoord.x < size.x || v_TexCoord.x > 1.0 - size.x || v_TexCoord.y < size.y || v_TexCoord.y > 1.0 - size.y)
					FragColor = v_Color2;
			break;
		}
		if (v_Flags.z > 0u)
			FragColor.a *= (float(v_Flags.z) * 0.01);
	}

	if (u_IsGlide && texture(u_MaskTexture, (gl_FragCoord.xy - u_Viewport.xy) / u_Viewport.zw).r > 0.1)
		FragColor.a = 0.0;
}

#endif
