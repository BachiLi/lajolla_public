#pragma once

#include "lajolla.h"
#include "vector.h"

struct Camera;
struct PathVertex;

/// Your typical Ray data structure!
struct Ray {
    Vector3 org, dir;
    Real tnear, tfar;
};

/// We adopt an approach for ray differentials
/// that is used in Renderman.
/// See Section 6.6 in "RenderMan: 
/// An Advanced Path Tracing Architecture for Movie Rendering"
/// https://graphics.pixar.com/library/RendermanTog2018/paper.pdf
/// The idea is to simplify Igehy's ray differential by only
/// storing two quantities: a "radius" that describes positional
/// differential, and a "spread" that describes directional differential.

/// For glossy/diffuse surfaces, Renderman used a heuristics based on the
/// PDF of the sampling direction and use larger spread for low PDF.
/// Here we use an even simpler heuristics: we linearly blend
/// between the specular spread and a constant based on roughness.
struct RayDifferential {
    // Radius is approximately (length(dp/dx) + length(dp/dy)) / 2
    // Spread is approximately (length(dd/dx) + length(dd/dy)) / 2
    // They are signed: radius changes sign whenever it passes
    // the focal point, and spread is the derivative of the signed radius
    // traveled along the ray (dr/dt).
    // p is ray position, d is ray direction.
    Real radius = 0, spread = 0;
};

/// These functions propagate the ray differential information.

/// Update the radius (dp/dx) of a ray differential by propagating it over a distance.
inline Real transfer(const RayDifferential &r, Real dist) {
    return r.radius + r.spread * dist;
}

/// Update the spread (dd/dx) of a ray differential by scattering over a reflective surface.
/// Note that we use a roughness-based heuristic to estimate the thread by blending
/// between a pure specular spread and a flat 0.2 spread (diff_spread)
inline Real reflect(const RayDifferential &r,
                    Real mean_curvature,
                    Real roughness) {
    Real spec_spread = r.spread + 2 * mean_curvature * r.radius;
    Real diff_spread = copysign(Real(0.2), r.radius);
    Real alpha = roughness * roughness;
    return spec_spread * (1 - alpha) + diff_spread * alpha;
}

/// Update the spread (dd/dx) of a ray differential by scattering over a refractive surface.
/// The Renderman reference https://graphics.pixar.com/library/RendermanTog2018/paper.pdf
/// did not specify how they propagate ray differentials through the refraction.
/// We can derive this from Snell-Descartes's law.
/// Since sin(theta_i) = eta * sin(theta_o)
/// from small angle approximation we have
/// theta_o \approx 1/eta theta_i
/// Hence, denoting spread as s, we have
/// s' + kappa * r = 1/eta * (s + kappa * r)
/// where kappa is the mean curvature
/// Rearranging we have
/// s' = 1/eta * s + (1/eta - 1) kappa * r
inline Real refract(const RayDifferential &r,
                    Real mean_curvature,
                    Real eta,
                    Real roughness) {
    Real q = 1 / eta;
    Real spec_spread = q * r.spread +
                       (q - 1) * mean_curvature * r.radius;
    Real diff_spread = copysign(Real(0.2), r.radius);
    Real alpha = min(Real(1),
        fabs(q - 1) * roughness * roughness);
    return spec_spread * (1 - alpha) + diff_spread * alpha;
}
