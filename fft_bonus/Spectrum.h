#pragma once

#include <string>
#include <vector>

/* A grayscale image with values in [0, 1], stored row by row (top row first) */
struct GrayImage
{
    int width = 0;
    int height = 0;
    std::vector<double> pixels;

    double& at(int x, int y) { return pixels[y * width + x]; }
    double at(int x, int y) const { return pixels[y * width + x]; }
};

/* Converts the ray tracer's RGB bytes to grayscale (luminance) */
GrayImage toGray(const std::vector<unsigned char>& rgb, int width, int height);

/* The 2D DFT magnitude of a real image, computed with fftw_plan_dft_r2c_2d.
   The r2c transform only keeps the non-negative x-frequencies (the rest are mirror images,
   because the input is real), so the result is height x (width/2 + 1). */
struct Spectrum
{
    int width = 0;       // of the image
    int height = 0;
    int halfWidth = 0;   // width/2 + 1 columns
    std::vector<double> magnitude;  // |F(ky, kx)|, row ky, column kx

    double at(int kx, int ky) const { return magnitude[ky * halfWidth + kx]; }

    /* Signed vertical frequency of row ky: 0, 1, ..., H/2, then -(H/2 - 1), ..., -1 */
    int signedY(int ky) const { return (ky <= height / 2) ? ky : ky - height; }
};

Spectrum computeSpectrum(const GrayImage& image);

/* Highest frequencies (in cycles per image, per axis) whose magnitude is at least
   threshold * (strongest non-DC magnitude) */
struct MaxFrequency
{
    int kx = 0;
    int ky = 0;
    double peak = 0.0;   // strongest non-DC magnitude
};
MaxFrequency findMaxFrequency(const Spectrum& spectrum, double threshold);

/* Saves the magnitude spectrum as a grayscale PNG: linear scale, DC removed, frequency 0 in the center.
   Also saves "<path>_zoom.png" (linear) and "<path>_zoom_log.png" (log): frequencies up to zoomCycles, enlarged. */
void saveSpectrumImage(const Spectrum& spectrum, const std::string& path, int zoomCycles = 20);

/* Saves a grayscale image as a PNG */
void saveGray(const GrayImage& image, const std::string& path);

/* Reconstruction: scale a low-resolution image up to (width x height) */
GrayImage upsampleZeroPad(const GrayImage& image, int width, int height);   // ideal (sinc) interpolation
GrayImage upsampleBilinear(const GrayImage& image, int width, int height);  // linear interpolation

/* Root-mean-square difference between two images of the same size */
double rmse(const GrayImage& a, const GrayImage& b);
