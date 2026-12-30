// Offline preparation only. See ASSETS.md for sources and reproduction steps.
#include <QImage>
#include <algorithm>
#include <cmath>
#include <tiffio.h>
#include <vector>

constexpr int size = 4096;
constexpr double radius = 1737400.0;
constexpr double step = M_PI / 11520.0;

int main(int argc, char **argv) {
    if (argc != 3)
        return 1;
    QImage color(argv[1]);
    if (color.size() != QSize(8192, 4096))
        return 2;
    color = color.convertToFormat(QImage::Format_RGB32);
    TIFF *data = TIFFOpen(argv[2], "r");
    if (!data || TIFFScanlineSize(data) != 23040 * 2)
        return 3;
    std::vector<uint16_t> heights(23040 * 11520);
    for (int y = 0; y < 11520; ++y)
        if (TIFFReadScanline(data, heights.data() + y * 23040, y) < 0)
            return 4;
    TIFFClose(data);

    QImage surface(2*size, size, QImage::Format_RGB32), terrain(2*size, size, QImage::Format_RGB32);
    auto *colors = reinterpret_cast<QRgb *>(surface.bits());
    auto *relief = reinterpret_cast<QRgb *>(terrain.bits());
    // Equirectangular map. Along each latitude, find the eastern and
    // western horizons in the plane traversed by the sun. The curvature
    // term approximates the drop from the local tangent in metres.
#pragma omp parallel for
    for (int y = 0; y < size; ++y) {
        const double lat = M_PI * ((y + .5) / size - .5);
        const double c = cos(lat);
        const double spacing = radius * c * step;
        const int row = int(11520 * (lat / M_PI + .5));
        // Pad both ends through the antimeridian for horizon sampling.
        std::vector<uint16_t> padded(23040 + 1280);
        const auto *source = heights.data() + row * 23040;
        for (int j = -640; j < 23040+640; ++j)
            padded[j+640] = source[(j+23040)%23040];
        const auto *line = padded.data()+640;
        const auto *albedo =
            reinterpret_cast<const QRgb *>(color.constScanLine(int(4096 * (lat / M_PI + .5))));
        for (int x = 0; x < 2*size; ++x) {
            const int i = int((x+.5)*23040/(2*size));
            const auto h = line + i;
            auto horizon = [&](int side) {
                double highest = -1.;
                for (int k = 1; k <= 640; k += 1 + k / 14) {
                    double slope = (h[side * k] - h[0]) * .5 / (spacing * k) - .5 * step * k;
                    highest = std::max(highest, slope);
                }
                return highest;
            };
            // An angle in [-1,1] radians, with zero at 128.
            auto encode = [](double slope) {
                return std::clamp(int(round(128 + 127 * atan(slope))), 0, 255);
            };
            relief[y * 2*size + x] =
                qRgb(encode((h[1] - h[-1]) * .25 / spacing), encode(horizon(1)), encode(horizon(-1)));
            colors[y * 2*size + x] = albedo[x];
        }
    }
    return surface.save("surface.jpg", "JPEG", 96) && terrain.save("terrain.png") ? 0 : 5;
}
