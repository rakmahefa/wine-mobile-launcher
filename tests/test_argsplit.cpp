#include "argsplit.h"

#include <cstdio>

static int failures = 0;

static void check(const char *input, const QStringList &expected)
{
    const QStringList got = splitArguments(QString::fromUtf8(input));
    if (got != expected) {
        std::fprintf(stderr, "FAIL [%s] -> [%s]\n", input, qPrintable(got.join(QLatin1Char('|'))));
        ++failures;
    }
}

int main()
{
    check("", {});
    check("  -a   -b ", {"-a", "-b"});
    check("\"deux mots\" x", {"deux mots", "x"});
    check("'un \"deux\"'", {"un \"deux\""});
    check("\"\"", {""});
    check(R"(-dir C:\Jeux\Save)", {"-dir", R"(C:\Jeux\Save)"});
    check(R"(\\serveur\partage)", {R"(\\serveur\partage)"});
    check(R"("C:\Mes Jeux\x")", {R"(C:\Mes Jeux\x)"});
    check(R"(a\ b)", {"a b"});
    check(R"(\"q\")", {"\"q\""});
    check(R"(fin\)", {R"(fin\)"});
    return failures ? 1 : 0;
}
