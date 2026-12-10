#ifndef PROCEDURAL_SKY_HOSEK_WILKIE_H
#define PROCEDURAL_SKY_HOSEK_WILKIE_H

// CPU-side Hosek-Wilkie RGB sky coefficients for shader constant upload.
// Angles are radians; RGB values use linear sRGB primaries.
namespace TerrorProceduralSky
{
    struct HosekWilkieRGBParameters
    {
        // [channel][A..I], matching the analytic Hosek-Wilkie distribution.
        float coefficients[3][9];
        // [channel] normalization Z for the corresponding A..I set.
        float radiance[3];
        bool valid;
    };

    // Returns false and clears output when the sun is at/below the horizon or
    // an input is non-finite. Inputs are clamped to model domain:
    // elevation (0, pi/2], turbidity [1,10], ground albedo [0,1].
    // No allocation; intended to run only when environment parameters change.
    bool ComputeHosekWilkieRGB(float sunElevationRadians,
                               float turbidity,
                               float groundAlbedo,
                               HosekWilkieRGBParameters& output);
}

#endif // PROCEDURAL_SKY_HOSEK_WILKIE_H
