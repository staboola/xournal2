#include "AxisTicks.h"

#include <algorithm>  // for max
#include <charconv>   // for to_chars
#include <cmath>      // for floor, log10, pow

namespace xoj::graph {

namespace {
/// Number of decimals needed to write multiples of `step` exactly (step > 0)
int decimalsFor(double step) {
    for (int d = 0; d < 15; d++) {
        double scaled = step * std::pow(10.0, d);
        if (std::abs(scaled - std::round(scaled)) <= 1e-6 * scaled) {
            return d;
        }
    }
    return 15;
}

std::string fixed(double value, int decimals) {
    char buf[128];
    auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), value, std::chars_format::fixed, decimals);
    if (ec != std::errc()) {
        return "?";
    }
    std::string s(buf, ptr);
    if (s.find('.') != std::string::npos) {
        while (s.back() == '0') {
            s.pop_back();
        }
        if (s.back() == '.') {
            s.pop_back();
        }
    }
    if (s == "-0") {
        s = "0";
    }
    return s;
}
}  // namespace

double niceStep(double range, int targetCount) {
    if (!(range > 0) || !std::isfinite(range)) {
        return 1;
    }
    double raw = range / std::max(targetCount, 1);
    double mag = std::pow(10.0, std::floor(std::log10(raw)));
    double norm = raw / mag;
    double nice = norm < 1.5 ? 1 : (norm < 3.5 ? 2 : (norm < 7.5 ? 5 : 10));
    return nice * mag;
}

std::vector<double> niceTicks(double min, double max, int targetCount) {
    std::vector<double> ticks;
    if (!(max > min) || !std::isfinite(min) || !std::isfinite(max)) {
        return ticks;
    }
    double step = niceStep(max - min, targetCount);
    double k0 = std::ceil(min / step - 1e-9);
    double k1 = std::floor(max / step + 1e-9);
    if (k1 - k0 > 10000) {
        return ticks;
    }
    for (double k = k0; k <= k1; k += 1) {
        // k * step, not an accumulated sum, so there is no drift; k = 0 gives exactly 0
        double v = k * step;
        ticks.push_back(v == 0 ? 0.0 : v);  // no -0
    }
    return ticks;
}

double minorStep(double majorStep) {
    if (!(majorStep > 0)) {
        return majorStep;
    }
    double mag = std::pow(10.0, std::floor(std::log10(majorStep) + 1e-9));
    double mantissa = std::round(majorStep / mag);
    return mantissa == 2 ? majorStep / 4 : majorStep / 5;
}

std::string formatTick(double value, double step) {
    if (!std::isfinite(value)) {
        return "?";
    }
    if (!(step > 0) || !std::isfinite(step)) {
        step = std::abs(value) > 0 ? std::abs(value) : 1;
    }
    // Snap values that are "almost 0" relative to the step
    if (std::abs(value) < step * 1e-6) {
        return "0";
    }
    double absValue = std::abs(value);
    if (absValue >= 1e6 || step < 1e-4) {
        int exponent = static_cast<int>(std::floor(std::log10(absValue) + 1e-9));
        double scale = std::pow(10.0, exponent);
        double mantissa = value / scale;
        std::string s = fixed(mantissa, decimalsFor(step / scale));
        if (s == "10" || s == "-10") {
            // Rounding of the mantissa went up to the next power of ten
            s = s.substr(0, s.size() - 1);
            exponent++;
        }
        return s + "e" + std::to_string(exponent);
    }
    return fixed(value, decimalsFor(step));
}

std::string formatNumber(double value) {
    if (!std::isfinite(value)) {
        return "?";
    }
    if (value == 0) {
        return "0";
    }
    char buf[64];
    auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), value, std::chars_format::general, 12);
    if (ec != std::errc()) {
        return "?";
    }
    return std::string(buf, ptr);
}

}  // namespace xoj::graph
