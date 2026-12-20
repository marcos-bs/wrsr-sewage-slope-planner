#pragma once
// Verificações mínimas para os testes: contam falhas e seguem em frente.
#include <cmath>
#include <cstdio>

inline int g_checks = 0;
inline int g_failures = 0;

inline void checkTrue(bool ok, const char* text, const char* file, int line)
{
    ++g_checks;
    if (ok) return;
    ++g_failures;
    std::printf("%s(%d): FALHOU: %s\n", file, line, text);
}

inline void checkNear(double a, double b, double eps, const char* text, const char* file, int line)
{
    ++g_checks;
    if (std::fabs(a - b) <= eps) return;   // NaN nunca passa
    ++g_failures;
    std::printf("%s(%d): FALHOU: %s (%g e %g)\n", file, line, text, a, b);
}

inline int report()
{
    std::printf("%d verificacoes, %d falhas\n", g_checks, g_failures);
    return (g_failures != 0 || g_checks == 0) ? 1 : 0;
}

#define CHECK(cond) checkTrue(static_cast<bool>(cond), #cond, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, eps) checkNear((a), (b), (eps), #a " ~ " #b, __FILE__, __LINE__)
