/* FFT bonus: ray tracing, sampling and reconstruction.

   Usage (from inside "bin", after "make fft"):
     ./fft <scene.txt> [--checker S] [--ref R] [--threshold T]

   1. Ray trace the scene at a high reference resolution R x R.
   2. FFT the result and find the highest significant frequency per axis (>= T * strongest peak).
   3. Nyquist: render at N = 2 * f_max samples per axis, and below it (N / 2) to show aliasing.
   4. FFT those renders.
   5. Reconstruct each low-resolution render at R x R (zero-padding and bilinear) and compare
      with the reference.
   Everything is written to results/fft/<scene name>/ and summarized in report.txt. */

#include "Spectrum.h"

#include <Scene.h>
#include <RayTracer.h>

#include <stb/stb_image_write.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

struct Options
{
    std::string scenePath;
    float checkerSize = 0.5f;
    int referenceSize = 2048;
    double threshold = 0.01;
};

/* Renders the scene at width x height (one ray per pixel) and saves the color image */
static GrayImage renderGray(const RayTracer& tracer, int width, int height, const std::string& path)
{
    std::vector<unsigned char> rgb = tracer.render(width, height);
    stbi_write_png(path.c_str(), width, height, 3, rgb.data(), width * 3);
    return toGray(rgb, width, height);
}

/* Renders at a given resolution, FFTs it and reconstructs it at the reference size with both methods */
static void sampleAndReconstruct(const RayTracer& tracer, const GrayImage& reference, int nx, int ny,
                                 const std::string& label, const fs::path& folder, std::ostream& report)
{
    std::string tag = label + "_" + std::to_string(nx) + "x" + std::to_string(ny);
    GrayImage sampled = renderGray(tracer, nx, ny, (folder / (tag + ".png")).string());
    saveSpectrumImage(computeSpectrum(sampled), (folder / (tag + "_spectrum.png")).string());

    GrayImage zeroPad = upsampleZeroPad(sampled, reference.width, reference.height);
    GrayImage bilinear = upsampleBilinear(sampled, reference.width, reference.height);
    saveGray(zeroPad, (folder / (tag + "_recon_zeropad.png")).string());
    saveGray(bilinear, (folder / (tag + "_recon_bilinear.png")).string());

    report << std::left << std::setw(22) << (label + " " + std::to_string(nx) + "x" + std::to_string(ny))
           << "rays " << std::setw(9) << nx * ny
           << "RMSE zero-pad " << std::setw(9) << std::fixed << std::setprecision(4) << rmse(zeroPad, reference)
           << "RMSE bilinear " << rmse(bilinear, reference) << "\n";
}

int main(int argc, char* argv[])
{
    Options options;
    for (int k = 1; k < argc; k++)
    {
        std::string arg = argv[k];
        if (arg == "--checker" && k + 1 < argc)        { options.checkerSize = std::stof(argv[++k]); }
        else if (arg == "--ref" && k + 1 < argc)       { options.referenceSize = std::stoi(argv[++k]); }
        else if (arg == "--threshold" && k + 1 < argc) { options.threshold = std::stod(argv[++k]); }
        else                                           { options.scenePath = arg; }
    }
    if (options.scenePath.empty())
    {
        std::cerr << "Usage: ./fft <scene.txt> [--checker S] [--ref R] [--threshold T]" << std::endl;
        return 1;
    }

    Scene scene;
    if (!loadScene(options.scenePath, scene))
    {
        return 1;
    }
    Plane::checkerSize = options.checkerSize;
    RayTracer tracer(scene);

    // Output folder: results/fft/<scene>_s<checker size>/
    std::ostringstream name;
    name << fs::path(options.scenePath).stem().string() << "_s" << options.checkerSize;
    fs::path folder = fs::path("results") / "fft" / name.str();
    fs::create_directories(folder);

    std::ostringstream report;
    int R = options.referenceSize;
    report << "Scene " << options.scenePath << ", checker size " << options.checkerSize
           << ", screen " << scene.screenWidth << " x " << scene.screenHeight << " units\n";

    // 1-2. Reference render and its spectrum
    GrayImage reference = renderGray(tracer, R, R, (folder / "reference.png").string());
    Spectrum refSpectrum = computeSpectrum(reference);
    saveSpectrumImage(refSpectrum, (folder / "reference_spectrum.png").string());

    MaxFrequency fmax = findMaxFrequency(refSpectrum, options.threshold);
    report << "Reference " << R << "x" << R << " (its own Nyquist limit: " << R / 2 << " cycles per image)\n";
    report << "Threshold " << options.threshold * 100 << "% of the strongest non-DC peak\n";
    report << "f_max: " << fmax.kx << " cycles across the width, " << fmax.ky << " cycles across the height\n";
    report << "       = " << fmax.kx / scene.screenWidth << " x " << fmax.ky / scene.screenHeight
           << " cycles per scene unit\n";
    if (fmax.kx >= R / 2 - 1 || fmax.ky >= R / 2 - 1)
    {
        report << "WARNING: f_max reaches the reference's own Nyquist limit - the reference itself is "
                  "under-sampled at this threshold, so f_max is underestimated.\n";
    }

    // 3. Nyquist: at least 2 samples per cycle
    int nx = std::max(2, 2 * fmax.kx);
    int ny = std::max(2, 2 * fmax.ky);
    report << "Nyquist rate: " << nx << " x " << ny << " rays (2 * f_max per axis)\n\n";

    // 4-5. Render at, above and below the Nyquist rate; FFT; reconstruct; compare
    sampleAndReconstruct(tracer, reference, nx, ny, "nyquist", folder, report);
    sampleAndReconstruct(tracer, reference, std::max(2, nx / 2), std::max(2, ny / 2), "below_half", folder, report);
    sampleAndReconstruct(tracer, reference, std::max(2, nx / 4), std::max(2, ny / 4), "below_quarter", folder, report);
    sampleAndReconstruct(tracer, reference, std::min(R, nx * 2), std::min(R, ny * 2), "above_double", folder, report);

    std::cout << report.str();
    std::ofstream(folder / "report.txt") << report.str();
    std::cout << "Results in " << folder.string() << std::endl;
    return 0;
}
