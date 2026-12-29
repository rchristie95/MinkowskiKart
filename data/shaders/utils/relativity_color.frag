#ifndef RELATIVITY_VISUALS_ENABLED
#define RELATIVITY_VISUALS_ENABLED
bool relativityVisualsEnabled()
{
    return u_relativity_params.x > 0.5;
}
#endif

bool dopplerVisualsEnabled()
{
    return u_relativity_params.y > 0.01;
}

bool dopplerScannerEnabled()
{
    return u_relativity_observer_pos.w > 0.5;
}

// Aspect-corrected distance from screen centre, in units where the scanner
// circle radii below are comparable across arbitrary resolutions.
float dopplerScannerRadius()
{
    vec2 uv = gl_FragCoord.xy / u_screen;
    float aspect = u_screen.x / max(u_screen.y, 1.0);
    vec2 d = (uv - vec2(0.5)) * vec2(aspect, 1.0);
    return length(d);
}

// Scanner geometry. Kept in one place so tweaks stay consistent.
#define SCANNER_INNER_RADIUS 0.14
#define SCANNER_OUTER_RADIUS 0.18
#define SCANNER_RING_WIDTH   0.006
#define SCANNER_RING_COLOR   vec3(0.55, 0.95, 1.0)

// Mask used to blend Doppler-shifted colour with the scanner interior:
// 1.0 outside the scanner ring (full Doppler), 0.0 inside the inner radius.
// Returns a constant 1.0 when scanner mode is off so the existing Doppler
// shift on other triggers (banana squash, attachments, plunger) is unaffected.
float dopplerScannerMask()
{
    if (!dopplerScannerEnabled()) return 1.0;
    return smoothstep(SCANNER_INNER_RADIUS, SCANNER_OUTER_RADIUS,
                      dopplerScannerRadius());
}

// BT.709 luminance — the scanner interior is desaturated to a monochrome
// instrument readout instead of showing the raw scene colour.
vec3 dopplerScannerMonochrome(vec3 color)
{
    float y = dot(color, vec3(0.2126, 0.7152, 0.0722));
    // Subtle green-tint bias for a CRT/oscilloscope feel without hiding detail.
    return y * vec3(0.85, 1.0, 0.9);
}

// Bright ring drawn at the boundary of the scanner window to frame the view
// like instrumentation. Returns intensity in [0, 1] for additive mixing.
float dopplerScannerRing()
{
    if (!dopplerScannerEnabled()) return 0.0;
    float r = dopplerScannerRadius();
    float center = 0.5 * (SCANNER_INNER_RADIUS + SCANNER_OUTER_RADIUS);
    float d = abs(r - center);
    return 1.0 - smoothstep(0.0, SCANNER_RING_WIDTH, d);
}

// Constants and code of the color shift are from OpenRelativity,
// https://github.com/MITGameLab/OpenRelativity
// Copyright (c) 2013 Massachusetts Institute of Technology, MIT License,
// see licenses/OpenRelativity-MIT.txt
#define xla 0.39952807612909519
#define xlb 444.63156780935032
#define xlc 20.095464678736523

#define xha 1.1305579611401821
#define xhb 593.23109262398259
#define xhc 34.446036241271742

#define ya 1.0098874822455657
#define yb 556.03724875218927
#define yc 46.184868454550838

#define za 2.0648400466720593
#define zb 448.45126344558236
#define zc 22.357297606503543

#define IR_RANGE 400.0
#define IR_START 700.0
#define UV_RANGE 380.0
#define UV_START 0.0

vec3 RGBToXYZC(float r, float g, float b)
{
    vec3 xyz;
    xyz.x = 0.13514*r + 0.120432*g + 0.057128*b;
    xyz.y = 0.0668999*r + 0.232706*g + 0.0293946*b;
    xyz.z = 0.0*r + 0.0000218959*g + 0.358278*b;
    return xyz;
}

vec3 XYZToRGBC(float x, float y, float z)
{
    vec3 rgb;
    rgb.x = 9.94845*x - 5.1485*y - 1.16389*z;
    rgb.y = -2.86007*x + 5.77745*y - 0.0179627*z;
    rgb.z = 0.000174791*x - 0.000353084*y + 2.79113*z;
    return rgb;
}

vec3 weightFromXYZCurves(vec3 xyz)
{
    vec3 returnVal;
    returnVal.x = 0.0735806 * xyz.x - 0.0380793 * xyz.y - 0.00860837 * xyz.z;
    returnVal.y = -0.0665378 * xyz.x + 0.134408 * xyz.y - 0.000417865 * xyz.z;
    returnVal.z = 0.00000299624 * xyz.x - 0.00000605249 * xyz.y + 0.0484424 * xyz.z;
    return returnVal;
}

float getXFromCurve(vec3 param, float shift)
{
    float top1 = param.x * xla * exp(-(pow((param.y*shift) - xlb, 2.0)/(2.0*(pow(param.z*shift, 2.0)+pow(xlc, 2.0))))) * sqrt(2.0*3.14159265358979323);
    float bottom1 = sqrt(1.0/pow(param.z*shift, 2.0) + 1.0/pow(xlc, 2.0)); 

    float top2 = param.x * xha * exp(-(pow((param.y*shift) - xhb, 2.0)/(2.0*(pow(param.z*shift, 2.0)+pow(xhc, 2.0))))) * sqrt(2.0*3.14159265358979323);
    float bottom2 = sqrt(1.0/pow(param.z*shift, 2.0) + 1.0/pow(xhc, 2.0));

    return (top1/bottom1) + (top2/bottom2);
}

float getYFromCurve(vec3 param, float shift)
{
    float top = param.x * ya * exp(-(pow((param.y*shift) - yb, 2.0)/(2.0*(pow(param.z*shift, 2.0)+pow(yc, 2.0))))) * sqrt(2.0*3.14159265358979323);
    float bottom = sqrt(1.0/pow(param.z*shift, 2.0) + 1.0/pow(yc, 2.0)); 
    return top/bottom;
}

float getZFromCurve(vec3 param, float shift)
{
    float top = param.x * za * exp(-(pow((param.y*shift) - zb, 2.0)/(2.0*(pow(param.z*shift, 2.0)+pow(zc, 2.0))))) * sqrt(2.0*3.14159265358979323);
    float bottom = sqrt(1.0/pow(param.z*shift, 2.0) + 1.0/pow(zc, 2.0));
    return top/bottom;
}

vec3 constrainRGB(float r, float g, float b)
{
    float w;
    w = (0.0 < r) ? 0.0 : r;
    w = (w < g) ? w : g;
    w = (w < b) ? w : b;
    w = -w;
    
    if (w > 0.0) {
        r += w;  g += w; b += w;
    }
    w = r;
    w = (w < g) ? g : w;
    w = (w < b) ? b : w;

    if (w > 1.0)
    {
        r /= w;
        g /= w;
        b /= w;
    }	
    return vec3(r, g, b);
}

// Composite the scanner overlay (monochrome interior + bright framing ring)
// on top of `shifted` (Doppler-shifted colour) using `color` as the unshifted
// reference for the instrument readout. When scanner mode is off this is a
// straight pass-through of `shifted`, so every early-return below can just
// run its own result through this helper and still draw the ring / interior
// when the shift itself is a no-op (low speed, view-aligned, etc.).
vec3 applyScannerOverlay(vec3 shifted, vec3 color)
{
    if (!dopplerScannerEnabled()) return shifted;
    vec3 interior = dopplerScannerMonochrome(color);
    vec3 composed = mix(interior, shifted, dopplerScannerMask());
    return mix(composed, SCANNER_RING_COLOR, dopplerScannerRing());
}

// The realistic Doppler effect for a broad spectrum, used after a photon hit and
// with the option for true redshift and blueshift.
// Sunlight and what surfaces reflect are continuous, so other parts of the
// spectrum move into view instead of leaving rings of pure colors.

// How much a surface with this color reflects at a wavelength in nm. Unknown
// parts: leaves are bright in the infrared. The sky is dark there, but bright in
// the ultraviolet, and other materials are a bit darker there.
float getReflection(vec3 color, float wavelength)
{
    float blue = max(color.b - max(color.r, color.g), 0.0) / max(color.b, 1e-4);
    float infrared = color.r * (1.0 - 0.7 * blue) +
        1.5 * max(color.g - max(color.r, color.b), 0.0);
    if (wavelength < 465.0)
        return color.b * mix(mix(0.5, 1.1, blue), 1.0,
            clamp((wavelength - 300.0) / 165.0, 0.0, 1.0));
    if (wavelength < 550.0)
        return mix(color.b, color.g, (wavelength - 465.0) / 85.0);
    if (wavelength < 610.0)
        return mix(color.g, color.r, (wavelength - 550.0) / 60.0);
    return mix(color.r, infrared, clamp((wavelength - 610.0) / 290.0, 0.0, 1.0));
}

// doppler is received / emitted frequency
vec3 getBroadDopplerShift(vec3 color, float doppler)
{
    const vec3 WAVELENGTHS = vec3(610.0, 550.0, 465.0);
    vec3 shifted = vec3(getReflection(color, WAVELENGTHS.r * doppler),
                        getReflection(color, WAVELENGTHS.g * doppler),
                        getReflection(color, WAVELENGTHS.b * doppler));
    // Light of the sun (5800 K) looks like that of a star with another
    // temperature, which contains the change of its intensity
    vec3 x = vec3(14387769.0 / 5800.0) / WAVELENGTHS;
    vec3 light = (exp(x) - 1.0) / (exp(x / doppler) - 1.0);
    float brightness = dot(light, vec3(0.2126, 0.7152, 0.0722));
    // The eye adapts to the brightness, which changes by a factor of 1000
    return shifted * (light / max(brightness, 1e-6)) *
        clamp(pow(brightness, 0.2), 0.4, 1.0);
}

// packed_glow is the glow channel of the surface, see doppler_mark.frag
vec3 applyDopplerShift(vec3 color, vec3 view_dir, float packed_glow)
{
    if (!dopplerVisualsEnabled()) return color;

    // Moving objects, also seen by an observer at rest
    float object_doppler = unpackDoppler(u_relativity_params.y, packed_glow);
    if (object_doppler > 0.0)
    {
        if (object_doppler == 1.0) return color;
        return mix(color, getBroadDopplerShift(color,
            clamp(object_doppler, 0.2, 5.0)),
            min(u_relativity_params.y - 1.0, 1.0));
    }

    vec3 beta = u_relativity_beta.xyz;
    float beta2 = dot(beta, beta);
    if (beta2 < 1e-6 || beta2 >= 1.0) return applyScannerOverlay(color, color);

    float gamma = clamp(u_relativity_params.z, 1.0, 100.0);
    float shift = gamma * (1.0 - dot(beta, view_dir));

    if (shift < 0.01 || shift > 100.0) return applyScannerOverlay(color, color);
    if (shift > 0.999 && shift < 1.001) return applyScannerOverlay(color, color);

    // Above 1 is the realistic effect, which is blended in by the rest
    if (u_relativity_params.y > 1.0005)
    {
        return mix(color, getBroadDopplerShift(color, clamp(1.0 / shift, 0.2, 5.0)),
                   min(u_relativity_params.y - 1.0, 1.0));
    }

    vec3 xyz = RGBToXYZC(color.r, color.g, color.b);
    if (any(isnan(xyz)) || any(isinf(xyz))) return applyScannerOverlay(color, color);

    vec3 weights = weightFromXYZCurves(xyz);
    vec3 rParam = vec3(weights.x, 615.0, 8.0);
    vec3 gParam = vec3(weights.y, 550.0, 4.0);
    vec3 bParam = vec3(weights.z, 463.0, 5.0);
    vec3 UVParam = vec3(0.02, UV_START + UV_RANGE*0.0, 5.0);
    vec3 IRParam = vec3(0.02, IR_START + IR_RANGE*0.0, 5.0);

    float invShift = 1.0 / shift;
    float shift3 = invShift * invShift * invShift;

    float xf = shift3 * (getXFromCurve(rParam, shift) + getXFromCurve(gParam, shift) + getXFromCurve(bParam, shift) + getXFromCurve(IRParam, shift) + getXFromCurve(UVParam, shift));
    float yf = shift3 * (getYFromCurve(rParam, shift) + getYFromCurve(gParam, shift) + getYFromCurve(bParam, shift) + getYFromCurve(IRParam, shift) + getYFromCurve(UVParam, shift));
    float zf = shift3 * (getZFromCurve(rParam, shift) + getZFromCurve(gParam, shift) + getZFromCurve(bParam, shift) + getZFromCurve(IRParam, shift) + getZFromCurve(UVParam, shift));

    if (isnan(xf) || isnan(yf) || isnan(zf) || isinf(xf) || isinf(yf) || isinf(zf))
        return applyScannerOverlay(color, color);

    vec3 rgbFinal = XYZToRGBC(xf, yf, zf);
    vec3 shifted = constrainRGB(rgbFinal.x, rgbFinal.y, rgbFinal.z);
    return applyScannerOverlay(shifted, color);
}
