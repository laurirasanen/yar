#pragma once

#include <format>
#include <string>

namespace yar
{
#define ARRAY_SIZE(A) (sizeof(A) / sizeof(*A))

#define RAND_ELEMENT(ARR) (ARR[Random::Value(ARRAY_SIZE(ARR))])

#define RAND_STR(LEN, STR)                                                   \
    {                                                                        \
        const char characters[] = {                                          \
            'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', \
            'o', 'n', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z'  \
        };                                                                   \
        STR.resize(LEN);                                                     \
        for (size_t i = 0; i < STR.size(); i++)                              \
        {                                                                    \
            STR[i] = RAND_ELEMENT(characters);                               \
        }                                                                    \
    }

#define RAND_BARYCENTRIC(R, V0, V1, V2)            \
    {                                              \
        const float x = Random::Value(1.0f);       \
        const float y = Random::Value(1.0f);       \
        const float q = std::abs(x - y);           \
        const float s = q;                         \
        const float t = 0.5f * (x + y - q);        \
        const float u = 1.0f - 0.5f * (q + x + y); \
        R             = s * V0 + t * V1 + u * V2;  \
    }

#define MIN(A, B) (A < B ? A : B)
#define MAX(A, B) (A > B ? A : B)

#define CLAMP(VAL, LOW, HIGH) (MIN(HIGH, MAX(LOW, VAL)))

#define LERP(A, B, T) (A + T * (B - A))

class Random
{
  public:
    static double Value(double max)
    {
        return max * static_cast<double>(rand()) / RAND_MAX;
    }

    static float Value(float max)
    {
        return max * static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
    }

    static int Value(int max)
    {
        return rand() % max;
    }

    static size_t Value(size_t max)
    {
        return static_cast<size_t>(rand()) % max;
    }
};

class Numbers
{
  public:
    static std::string Pretty(size_t n)
    {
        if (n < 1000)
        {
            return std::format("{}", n);
        }
        if (n < 1000000)
        {
            return std::format("{:.1f}K", static_cast<double>(n) / 1000);
        }

        return std::format("{:.1f}M", static_cast<double>(n) / 1000000);
    }
};
}; // namespace yar
