#include "Spectrum.h"

#include <fftw3/fftw3.h>
#include <stb/stb_image_write.h>

#include <algorithm>
#include <cmath>

GrayImage toGray(const std::vector<unsigned char>& rgb, int width, int height)
{
    GrayImage image;
    image.width = width;
    image.height = height;
    image.pixels.resize(width * height);
    for (int i = 0; i < width * height; i++)
    {
        // Standard luminance weights (for a white material all three channels are equal anyway)
        image.pixels[i] = (0.299 * rgb[i * 3] + 0.587 * rgb[i * 3 + 1] + 0.114 * rgb[i * 3 + 2]) / 255.0;
    }
    return image;
}

Spectrum computeSpectrum(const GrayImage& image)
{
    Spectrum spectrum;
    spectrum.width = image.width;
    spectrum.height = image.height;
    spectrum.halfWidth = image.width / 2 + 1;

    // FFTW wants its own aligned buffers
    double* in = fftw_alloc_real(image.width * image.height);
    fftw_complex* out = fftw_alloc_complex(image.height * spectrum.halfWidth);
    std::copy(image.pixels.begin(), image.pixels.end(), in);

    // Real-to-complex 2D DFT (rows = height = n0, columns = width = n1)
    fftw_plan plan = fftw_plan_dft_r2c_2d(image.height, image.width, in, out, FFTW_ESTIMATE);
    fftw_execute(plan);

    spectrum.magnitude.resize(image.height * spectrum.halfWidth);
    for (int i = 0; i < image.height * spectrum.halfWidth; i++)
    {
        spectrum.magnitude[i] = std::hypot(out[i][0], out[i][1]);
    }

    fftw_destroy_plan(plan);
    fftw_free(in);
    fftw_free(out);
    return spectrum;
}

MaxFrequency findMaxFrequency(const Spectrum& spectrum, double threshold)
{
    MaxFrequency result;

    // Strongest component, not counting DC (kx = ky = 0, the average brightness)
    for (int ky = 0; ky < spectrum.height; ky++)
    {
        for (int kx = 0; kx < spectrum.halfWidth; kx++)
        {
            if (kx == 0 && ky == 0)
            {
                continue;
            }
            result.peak = std::max(result.peak, spectrum.at(kx, ky));
        }
    }

    // Highest |frequency| per axis that is still above threshold * peak
    double limit = threshold * result.peak;
    for (int ky = 0; ky < spectrum.height; ky++)
    {
        for (int kx = 0; kx < spectrum.halfWidth; kx++)
        {
            if ((kx == 0 && ky == 0) || spectrum.at(kx, ky) < limit)
            {
                continue;
            }
            result.kx = std::max(result.kx, kx);
            result.ky = std::max(result.ky, std::abs(spectrum.signedY(ky)));
        }
    }
    return result;
}

/* The full spectrum with frequency 0 in the center ("fftshift"), +ky pointing up, as a W x H grid.
   DC (the average brightness) is set to 0: it says nothing about the pattern's transitions. */
static std::vector<double> centeredMagnitude(const Spectrum& spectrum)
{
    int W = spectrum.width, H = spectrum.height;
    std::vector<double> grid(W * H, 0.0);
    for (int ky = 0; ky < H; ky++)
    {
        for (int x = 0; x < W; x++)
        {
            // Rebuild the negative x-frequencies from symmetry: |F(-kx, -ky)| = |F(kx, ky)|
            int fx = x - W / 2;                          // centered frequency for output column x
            int fy = (ky <= H / 2) ? ky : ky - H;        // signed frequency of row ky
            int kx = std::abs(fx);
            int row = (fx >= 0) ? ky : ((H - ky) % H);   // mirrored row for negative fx
            int y = fy + H / 2;                          // centered row
            if (kx >= spectrum.halfWidth || y < 0 || y >= H || (kx == 0 && ky == 0))
            {
                continue;
            }
            grid[(H - 1 - y) * W + x] = spectrum.at(kx, row);   // flip so +ky points up
        }
    }
    return grid;
}

/* Writes a centered window of the grid (frequencies -Z..Z), each bin drawn as a block of pixels */
static void saveZoom(const std::vector<double>& grid, int W, int H, int Z, double maxValue,
                     bool logScale, const std::string& path)
{
    int block = std::max(1, 512 / (2 * Z + 1));
    int size = (2 * Z + 1) * block;
    std::vector<unsigned char> bytes(size * size);
    for (int zy = 0; zy < size; zy++)
    {
        for (int zx = 0; zx < size; zx++)
        {
            int x = W / 2 - Z + zx / block;
            int y = (H - 1 - H / 2) - Z + zy / block;  // row of frequency 0 is H - 1 - H/2 after the flip
            double v = grid[y * W + x];
            double n = logScale ? std::log1p(v) / std::log1p(maxValue) : v / maxValue;
            bytes[zy * size + zx] = static_cast<unsigned char>(255.0 * std::min(1.0, n));
        }
    }
    stbi_write_png(path.c_str(), size, size, 1, bytes.data(), size);
}

void saveSpectrumImage(const Spectrum& spectrum, const std::string& path, int zoomCycles)
{
    int W = spectrum.width, H = spectrum.height;
    std::vector<double> grid = centeredMagnitude(spectrum);
    double maxValue = *std::max_element(grid.begin(), grid.end());  // strongest non-DC component
    if (maxValue <= 0.0)
    {
        maxValue = 1.0;
    }

    // 1) Full spectrum, LINEAR scale: only the strong frequencies show up as bright points.
    //    Each point is drawn as a small dot (a max filter) so it stays visible in a large image;
    //    this enlarges the points without moving them.
    int radius = std::max(1, std::min(W, H) / 256);
    std::vector<unsigned char> bytes(W * H, 0);
    for (int y = 0; y < H; y++)
    {
        for (int x = 0; x < W; x++)
        {
            double v = grid[y * W + x];
            if (v <= 0.0)
            {
                continue;
            }
            unsigned char b = static_cast<unsigned char>(255.0 * std::min(1.0, v / maxValue));
            for (int dy = -radius; dy <= radius; dy++)
            {
                for (int dx = -radius; dx <= radius; dx++)
                {
                    int xx = x + dx, yy = y + dy;
                    if (xx >= 0 && xx < W && yy >= 0 && yy < H)
                    {
                        bytes[yy * W + xx] = std::max(bytes[yy * W + xx], b);
                    }
                }
            }
        }
    }
    stbi_write_png(path.c_str(), W, H, 1, bytes.data(), W);

    // 2) The center enlarged (frequencies -Z..Z), linear and log scale.
    //    Linear shows the few dominant points; log also shows the weak harmonics.
    int Z = std::min(zoomCycles, std::min(W, H) / 2 - 1);
    std::string base = path.substr(0, path.size() - 4);
    saveZoom(grid, W, H, Z, maxValue, false, base + "_zoom.png");
    saveZoom(grid, W, H, Z, maxValue, true, base + "_zoom_log.png");
}

void saveGray(const GrayImage& image, const std::string& path)
{
    std::vector<unsigned char> bytes(image.pixels.size());
    for (size_t i = 0; i < bytes.size(); i++)
    {
        bytes[i] = static_cast<unsigned char>(255.0 * std::clamp(image.pixels[i], 0.0, 1.0));
    }
    stbi_write_png(path.c_str(), image.width, image.height, 1, bytes.data(), image.width);
}

GrayImage upsampleZeroPad(const GrayImage& image, int width, int height)
{
    // Ideal reconstruction from sampling theory: keep the image's spectrum and add zeros for all
    // the higher frequencies (that the low-resolution image couldn't represent), then transform back
    // at the larger size. In the spatial domain this is interpolation with a sinc function.
    int w = image.width, h = image.height;
    int hw = w / 2 + 1, HW = width / 2 + 1;

    double* in = fftw_alloc_real(w * h);
    fftw_complex* small = fftw_alloc_complex(h * hw);
    std::copy(image.pixels.begin(), image.pixels.end(), in);
    fftw_plan forward = fftw_plan_dft_r2c_2d(h, w, in, small, FFTW_ESTIMATE);
    fftw_execute(forward);

    fftw_complex* big = fftw_alloc_complex(height * HW);
    std::fill(&big[0][0], &big[0][0] + 2 * height * HW, 0.0);
    for (int ky = 0; ky < h; ky++)
    {
        int fy = (ky <= h / 2) ? ky : ky - h;
        // The exact Nyquist row/column of an even-sized image is ambiguous (+N/2 and -N/2 are the
        // same bin); skipping it only drops the single highest frequency.
        if (h % 2 == 0 && std::abs(fy) == h / 2)
        {
            continue;
        }
        int bigRow = (fy >= 0) ? fy : fy + height;
        for (int kx = 0; kx < hw; kx++)
        {
            if (w % 2 == 0 && kx == w / 2)
            {
                continue;
            }
            big[bigRow * HW + kx][0] = small[ky * hw + kx][0];
            big[bigRow * HW + kx][1] = small[ky * hw + kx][1];
        }
    }

    GrayImage result;
    result.width = width;
    result.height = height;
    result.pixels.resize(width * height);
    double* outReal = fftw_alloc_real(width * height);
    fftw_plan backward = fftw_plan_dft_c2r_2d(height, width, big, outReal, FFTW_ESTIMATE);
    fftw_execute(backward);

    // FFTW doesn't normalize: forward then backward multiplies by the number of samples (w*h)
    for (int i = 0; i < width * height; i++)
    {
        result.pixels[i] = outReal[i] / (double(w) * h);
    }

    fftw_destroy_plan(forward);
    fftw_destroy_plan(backward);
    fftw_free(in);
    fftw_free(small);
    fftw_free(big);
    fftw_free(outReal);
    return result;
}

GrayImage upsampleBilinear(const GrayImage& image, int width, int height)
{
    GrayImage result;
    result.width = width;
    result.height = height;
    result.pixels.resize(width * height);
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            // Where the center of output pixel (x, y) lands in the input image (in input pixel units)
            double u = (x + 0.5) * image.width / width - 0.5;
            double v = (y + 0.5) * image.height / height - 0.5;
            u = std::clamp(u, 0.0, image.width - 1.0);
            v = std::clamp(v, 0.0, image.height - 1.0);
            int x0 = int(u), y0 = int(v);
            int x1 = std::min(x0 + 1, image.width - 1), y1 = std::min(y0 + 1, image.height - 1);
            double fx = u - x0, fy = v - y0;

            // Blend the 4 surrounding samples by distance
            double top = (1 - fx) * image.at(x0, y0) + fx * image.at(x1, y0);
            double bottom = (1 - fx) * image.at(x0, y1) + fx * image.at(x1, y1);
            result.at(x, y) = (1 - fy) * top + fy * bottom;
        }
    }
    return result;
}

double rmse(const GrayImage& a, const GrayImage& b)
{
    double sum = 0.0;
    for (size_t i = 0; i < a.pixels.size(); i++)
    {
        double d = a.pixels[i] - b.pixels[i];
        sum += d * d;
    }
    return std::sqrt(sum / a.pixels.size());
}
