//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2013 the SuperTuxKart team
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.


// motion_blur.frag

// The actual boost amount (which linearly scales the blur to be shown).
// should be in the range [0.0, 1.0], though a larger value might make
// the blurring too string. Atm we are using [0, 0.5].
uniform float boost_amount;

// The color buffer to use.
uniform sampler2D color_buffer;
uniform sampler2D dtex;

// Center (in texture coordinates) at which the kart is. A small circle
// around this center is not blurred (see mask_radius below)
uniform vec2 center;

// Radius of mask around the character in which no blurring happens
// so that the kart doesn't get blurred.
uniform float mask_radius;

uniform mat4 previous_viewproj;

// Part of the movement since the last frame that is blurred without a boost
uniform float exposure;

// Longest mild blur, proportional to the speed of the kart
uniform float blur_limit;

// Where the kart is seen, and its size. It is not blurred.
uniform vec2 kart_center;
uniform float kart_size;

out vec4 FragColor;

// Number of samples used for blurring
#define NB_SAMPLES 8

#stk_include "utils/getPosFromUVDepth.frag"

void main()
{
    vec2 texcoords = gl_FragCoord.xy / u_screen;

    // Sample the color buffer
    vec3 color = texture(color_buffer, texcoords).rgb;

    float z = texture(dtex, texcoords).x;
    vec4 ViewPos = getPosFromUVDepth(vec3(texcoords, z), u_inverse_projection_matrix);
    vec4 OldScreenPos = previous_viewproj * u_inverse_view_matrix * ViewPos;
    OldScreenPos /= OldScreenPos.w;
    OldScreenPos = .5 * OldScreenPos + .5;

    // Compute the blur direction.
    // IMPORTANT: we don't normalize it so that it avoids a glitch around 'center',
    // plus it naturally scales the motion blur in a cool way :)
    vec2 blur_dir = texcoords - OldScreenPos.xy;

    // Compute the blurring factor:
    // - apply the mask, i.e. no blurring in a small circle around the kart
    float blur_factor = max(0.0, length(texcoords - center) - mask_radius);

    // - apply the boost amount
    blur_factor *= boost_amount;

    // Scale the blur direction
    blur_dir *= blur_factor;

    // Compute the blur
    // Mild blur at any time, same as in ge_shaders/displace_color.frag
    vec2 exposed = (texcoords - OldScreenPos.xy) * exposure;
    exposed *= blur_limit / (blur_limit + length(exposed) + 1e-6);
    exposed *= smoothstep(0.4, 1.1, length(texcoords * 2.0 - 1.0));
    blur_dir += exposed;

    // The kart of the player doesn't move relative to the camera
    vec2 to_kart = texcoords - kart_center;
    to_kart.x *= u_screen.x / u_screen.y;
    blur_dir *= smoothstep(kart_size, 1.8 * kart_size, length(to_kart));

    vec3 sharp = color;
    vec2 inc_vec = blur_dir / vec2(NB_SAMPLES);
    vec2 blur_texcoords = texcoords - inc_vec * float(NB_SAMPLES) / 2.;
    for(int i=1 ; i < NB_SAMPLES ; i++)
    {
        // Something much closer must not leave a ghost on what is behind
        float tap_z = texture(dtex, blur_texcoords).x;
        color += boost_amount <= 0.001 && 1.0 - tap_z > 1.3 * (1.0 - z) ?
            sharp : texture(color_buffer, blur_texcoords).rgb;
        blur_texcoords += inc_vec;
    }
    color /= vec3(NB_SAMPLES);
    FragColor = vec4(color, 1.0);
}
