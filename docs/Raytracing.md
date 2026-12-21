Yes. After inspecting the current `sndcds/grain` ray-tracing implementation, my assessment is:

- **Ray marching:** very feasible. You already have much of the numerical foundation in place.
- **Path tracing:** also feasible, but it needs a more substantial extension of the material/BSDF interface and renderer.

Importantly, I would build both on top of your existing ray-tracing architecture rather than introduce a separate rendering system.

## **1. Ray marching**

Strong foundation already exists

You already have an implementation of sphere tracing in `SolidSdf.hpp`, specifically `Detail::intersectSdf()`.

It already handles several important things:

- Intersects the ray with a bounding volume first.
- Uses the signed-distance function to advance along the ray.
- Accounts for non-normalized ray directions.
- Calculates surface normals numerically using central differences.
- Limits the number of iterations.
- Uses a conservative step factor to reduce the risk of stepping through small features.

You also have `SolidSdf.hpp` included in the public ray-tracing headers, and your renderer already works with the common `Geometry<T>` interface.

That means SDF geometry can participate in the existing scene graph and BVH, just like your analytical solids and triangle meshes.

**My recommendation:** keep the existing SDF intersection implementation as the foundation, but consider making the marching parameters configurable:

- Maximum steps
- Surface epsilon
- Minimum step distance
- Step safety factor
- Maximum ray distance

One important distinction: your current implementation is *sphere tracing for finding intersections*. A more general ray-marching renderer could additionally march through volumetric fields, density fields, or other distance-defined environments. That would be a later extension, not a requirement for the first implementation.

## **2. Path tracing**

Needs a BSDF extension

Your existing renderer is already a recursive ray tracer. It supports:

- Direct illumination from point lights.
- Shadow rays.
- Multiple reflection and refraction bounces.
- Lambertian and Phong shading.
- Mirror and dielectric materials.
- Composite BSDFs.
- Multiple samples per pixel and jittered sampling.

This is a very good starting point.

However, path tracing is not simply a matter of increasing `maxBounces`.

The main difference is how the next ray is selected.

Your current renderer asks the BSDF for deterministic reflection and refraction events:

```
const BSDFScatter<T> scatter =
    intersection.material->bsdf().sample(
        wo,
        intersection.normal,
        intersection.front_face
    );
```

For path tracing, the BSDF must also be able to randomly sample diffuse and glossy directions.

It should return information such as:

- Sampled outgoing direction
- BSDF value
- Probability density function (PDF)
- Whether the sample is reflective or transmissive
- Whether the event is delta (perfect mirror or ideal refraction)

The path tracer then accumulates radiance while tracking the path throughput.

Conceptually:

\\[ L = L\_{\mathrm{emission}} + f_r(\omega_i,\omega_o) L\_{\mathrm{incoming}} \frac{|\cos\theta|}{p(\omega_i)} \\]

This is the foundation for physically based Monte Carlo integration.

### **What I would change**

I would extend `BSDF<T>` with a proper sampling interface instead of replacing the existing one immediately.

For example, conceptually:

```
template <ScalarType T>
struct BSDFSample {
    Vec3<T> direction{};
    Color value = Color::black();

    T pdf = T{};

    bool is_delta = false;
    bool is_valid = false;
};
```

Then add a method to `BSDF<T>` for stochastic sampling.

This would allow you to implement:

| BSDF       | Path-tracing sampling                      |
| ---------- | ------------------------------------------ |
| Lambertian | Cosine-weighted hemisphere                 |
| Phong      | Diffuse + specular lobe sampling           |
| Mirror     | Perfect reflection, delta event            |
| Dielectric | Fresnel-based reflection/refraction        |
| Composite  | Proper component selection and probability |

There is one particularly important detail here: your current `CompositeBSDF` adds the contributions of its components. That works for the existing deterministic secondary-ray approach, but it is not sufficient for physically correct stochastic sampling. The path tracer needs to know which component was selected and account for its selection probability.

### **Renderer architecture**

I would preserve your current `Renderer<T>` and introduce separate rendering strategies.

For example:

```
class Renderer {
    // Existing renderer
};

class PathTracer {
    // Monte Carlo path tracing
};
```

Both would share the existing:

- `Scene<T>`
- `Camera<T>`
- `Ray<T>`
- `Intersection<T>`
- `Material<T>`
- `Geometry<T>`
- Acceleration structures

This keeps the existing renderer stable and allows you to compare the two approaches using the same scenes.

For the path tracer, I would add:

1. A path throughput accumulator.
2. Random BSDF sampling.
3. Russian roulette termination.
4. Emissive materials.
5. Next-event estimation for direct illumination.
6. Multiple importance sampling (MIS) once area lights are available.

Your current point lights are useful for an initial implementation, but area lights and emissive geometry will be important for realistic global illumination.

## **3. How the two techniques fit together**

One nice aspect of your architecture is that ray marching and path tracing are largely independent extensions.

**Shared rendering foundation**

**Scene / Camera / Ray / Intersection**

**Geometry**

Analytical solids, meshes, SDFs

**Ray intersection**

BVH + sphere tracing

**Materials**

Lambertian, Phong, mirror, dielectric

**BSDF sampling**

PDF + throughput

**Rendering algorithms**

**Ray tracer**

**Path tracer**

Your existing SDF geometry can therefore be used with both renderers. The path tracer does not need to know whether an intersection came from a triangle, an analytical solid, or an SDF.

## **4. My suggested implementation order**

I would approach this in five manageable steps:

1. **Improve the BSDF interface:** introduce stochastic sampling, PDFs and delta-event information while preserving the existing interface.
2. **Implement path tracing:** start with Lambertian materials, point lights and the existing background.
3. **Extend materials:** add proper Phong sampling, mirror and dielectric sampling, then composite BSDF support.
4. **Improve lighting:** emissive materials, area lights and MIS.
5. **Improve ray marching:** configurable marching parameters, additional SDF primitives and eventually volumetric marching.

One additional architectural improvement worth considering is separating the integrator from the pixel renderer. This would let you eventually have a `DirectLightingIntegrator`, `PathTracingIntegrator` and potentially a `NormalIntegrator` or `DepthIntegrator`, without duplicating image sampling, camera-ray generation and image output.

## **My conclusion**

I think your current architecture is a good basis for both techniques. I would not redesign the geometry or scene system.

The most important architectural work is the BSDF sampling interface. Once that is in place, path tracing becomes a natural extension rather than a parallel implementation.

**I would start with the BSDF interface and a minimal diffuse path tracer.** That gives you a clean foundation for global illumination without disturbing the ray tracer you already have.


## **3. Audio ray tracing**