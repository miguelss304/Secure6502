#include "examples/ExamplePrograms.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

using namespace secure6502;

namespace {

enum class ModeChoice { CLASSIC, SECURE, BOTH };
enum class PolicyChoice { HALT, VECTOR, BOTH };

struct Options {
    std::string example = "all";
    ModeChoice mode = ModeChoice::BOTH;
    PolicyChoice policy = PolicyChoice::BOTH;
    size_t max_steps = 10000;
    bool csv = false;
    bool list = false;
    bool help = false;
};

void printUsage() {
    std::printf(
        "Uso: secure6502_cli [opciones]\n"
        "\n"
        "Ejecuta los experimentos comparativos del 6502 clasico vs. Secure6502.\n"
        "\n"
        "Opciones:\n"
        "  --list                     Lista los experimentos disponibles\n"
        "  --example <n|nombre|all>   Experimento a ejecutar (por defecto: all)\n"
        "  --mode <classic|secure|both>\n"
        "                             Modo de ejecucion (por defecto: both)\n"
        "  --policy <halt|vector|both>\n"
        "                             Politica ante violaciones en modo secure (por defecto: both)\n"
        "  --max-steps <n>            Limite de instrucciones por ejecucion (por defecto: 10000)\n"
        "  --csv                      Salida CSV, lista para tablas del articulo\n"
        "  --help                     Muestra esta ayuda\n");
}

bool parseArgs(int argc, char** argv, Options& opt) {
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](std::string& out) -> bool {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "Falta el valor de %s\n", a.c_str());
                return false;
            }
            out = argv[++i];
            return true;
        };
        std::string v;

        if (a == "--help" || a == "-h") {
            opt.help = true;
        } else if (a == "--list") {
            opt.list = true;
        } else if (a == "--csv") {
            opt.csv = true;
        } else if (a == "--example") {
            if (!next(v)) return false;
            opt.example = v;
        } else if (a == "--mode") {
            if (!next(v)) return false;
            if (v == "classic") opt.mode = ModeChoice::CLASSIC;
            else if (v == "secure") opt.mode = ModeChoice::SECURE;
            else if (v == "both") opt.mode = ModeChoice::BOTH;
            else { std::fprintf(stderr, "Modo invalido: %s\n", v.c_str()); return false; }
        } else if (a == "--policy") {
            if (!next(v)) return false;
            if (v == "halt") opt.policy = PolicyChoice::HALT;
            else if (v == "vector") opt.policy = PolicyChoice::VECTOR;
            else if (v == "both") opt.policy = PolicyChoice::BOTH;
            else { std::fprintf(stderr, "Politica invalida: %s\n", v.c_str()); return false; }
        } else if (a == "--max-steps") {
            if (!next(v)) return false;
            char* end = nullptr;
            unsigned long long n = std::strtoull(v.c_str(), &end, 10);
            if (end == v.c_str() || *end != '\0' || n == 0) {
                std::fprintf(stderr, "Valor invalido para --max-steps: %s\n", v.c_str());
                return false;
            }
            opt.max_steps = static_cast<size_t>(n);
        } else {
            std::fprintf(stderr, "Argumento desconocido: %s\n", a.c_str());
            return false;
        }
    }
    return true;
}

const char* modeLabel(const ExperimentResult& r) {
    return r.secure ? "Secure6502" : "Clasico";
}

const char* policyLabel(const ExperimentResult& r) {
    if (!r.secure) return "-";
    return r.policy == ViolationPolicy::VECTOR ? "VECTOR" : "HALT";
}

const char* accessLabel(AccessType op) {
    switch (op) {
        case AccessType::READ:    return "READ";
        case AccessType::WRITE:   return "WRITE";
        case AccessType::EXECUTE: return "EXECUTE";
    }
    return "?";
}

const char* privilegeLabel(PrivilegeMode m) {
    return m == PrivilegeMode::SUPERVISOR ? "SUPERVISOR" : "USER";
}

unsigned long long ull(uint64_t v) { return static_cast<unsigned long long>(v); }

void printList() {
    std::printf("Experimentos disponibles:\n");
    for (const auto& p : examplePrograms()) {
        std::printf("  %d  %-11s %s\n       %s\n", p.id, p.name.c_str(), p.title.c_str(),
                    p.description.c_str());
    }
}

void printCsvHeader() {
    std::printf("experimento,modo,politica,resultado,pasos,ciclos,lecturas,escrituras,fetches,"
                "violaciones,sonda_inicial,sonda_final,alterada\n");
}

void printCsvRow(const ExampleProgram& p, const ExperimentResult& r) {
    std::printf("%d,%s,%s,%s,%llu,%llu,%llu,%llu,%llu,%zu,0x%02X,0x%02X,%s\n",
                p.id, modeLabel(r), policyLabel(r), r.outcome.c_str(),
                ull(r.steps), ull(r.cycles), ull(r.bus_reads), ull(r.bus_writes),
                ull(r.bus_fetches), r.violations,
                static_cast<unsigned>(r.probe_initial), static_cast<unsigned>(r.probe_value),
                r.probeChanged() ? "SI" : "NO");
}

void printTableHeader(const ExampleProgram& p) {
    std::printf("\n=== Experimento %d: %s ===\n", p.id, p.title.c_str());
    std::printf("%s\n", p.description.c_str());
    std::printf("Sonda: %s\n\n", p.probe_label.c_str());
    std::printf("  %-11s %-8s %-34s %5s %7s %5s %5s %6s %5s  %-9s %s\n",
                "Modo", "Politica", "Resultado", "Pasos", "Ciclos", "Lect", "Escr",
                "Fetch", "Viol", "Sonda", "Alterada");
}

void printTableRow(const ExperimentResult& r) {
    char probe[16];
    std::snprintf(probe, sizeof(probe), "$%02X->$%02X",
                  static_cast<unsigned>(r.probe_initial), static_cast<unsigned>(r.probe_value));
    std::printf("  %-11s %-8s %-34s %5llu %7llu %5llu %5llu %6llu %5zu  %-9s %s\n",
                modeLabel(r), policyLabel(r), r.outcome.c_str(),
                ull(r.steps), ull(r.cycles), ull(r.bus_reads), ull(r.bus_writes),
                ull(r.bus_fetches), r.violations, probe, r.probeChanged() ? "SI" : "NO");
}

void printViolationDetail(const ExperimentResult& r) {
    if (!r.violation) return;
    const SecurityViolationEvent& v = *r.violation;
    std::printf("    [%s/%s] %s en $%04X desde %s (PC=$%04X, ciclo %llu)\n",
                modeLabel(r), policyLabel(r), accessLabel(v.operation), v.target_address,
                privilegeLabel(v.mode), v.instruction_pc, ull(v.cycle));
}

} // namespace

int main(int argc, char** argv) {
    Options opt;
    if (!parseArgs(argc, argv, opt)) {
        std::fprintf(stderr, "\n");
        printUsage();
        return 2;
    }

    if (opt.help) {
        printUsage();
        return 0;
    }
    if (opt.list) {
        printList();
        return 0;
    }

    std::vector<const ExampleProgram*> selected;
    if (opt.example == "all") {
        for (const auto& p : examplePrograms()) selected.push_back(&p);
    } else {
        const ExampleProgram* p = findExampleProgram(opt.example);
        if (!p) {
            std::fprintf(stderr, "Experimento desconocido: %s (use --list)\n", opt.example.c_str());
            return 2;
        }
        selected.push_back(p);
    }

    // Configuraciones a ejecutar: (seguridad activa, politica)
    std::vector<std::pair<bool, ViolationPolicy>> runs;
    if (opt.mode != ModeChoice::SECURE) {
        runs.push_back({false, ViolationPolicy::HALT});
    }
    if (opt.mode != ModeChoice::CLASSIC) {
        if (opt.policy != PolicyChoice::VECTOR) runs.push_back({true, ViolationPolicy::HALT});
        if (opt.policy != PolicyChoice::HALT)   runs.push_back({true, ViolationPolicy::VECTOR});
    }

    if (opt.csv) {
        printCsvHeader();
    }

    for (const ExampleProgram* p : selected) {
        std::vector<ExperimentResult> results;
        for (const auto& run : runs) {
            results.push_back(runExample(*p, run.first, run.second, opt.max_steps));
        }

        if (opt.csv) {
            for (const auto& r : results) printCsvRow(*p, r);
        } else {
            printTableHeader(*p);
            for (const auto& r : results) printTableRow(r);

            bool any_violation = false;
            for (const auto& r : results) any_violation = any_violation || r.violation.has_value();
            if (any_violation) {
                std::printf("\n  Violaciones registradas:\n");
                for (const auto& r : results) printViolationDetail(r);
            }
        }
    }

    return 0;
}
