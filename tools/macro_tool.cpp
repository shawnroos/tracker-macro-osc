// Command-line access to the plugin for tools/presets.py, through the same fake host as the tests.
//
//   macro_tool dump-params <out.tsv>   one line per parameter: id, name, default, min, max, stepped
//   macro_tool render <list.txt>       renders presets to WAV and prints one STAT line each
//
// Each line of <list.txt>: <wav path> TAB <phrase> TAB <note> TAB <id>=<value>;<id>=<value>;...
// Phrases: hold (one long note), pluck (four short notes), drum (four hits).
// STAT line: STAT, wav path, peak, RMS while sounding, finite (0/1), asleep at the end (0/1),
// and the fraction of the phrase that was audible.

#include "harness.h"
#include "stmlib/utils/random.h"

#include <fstream>
#include <sstream>

using namespace harness;

static int dumpParams(const Plugin& plugin, const char* path)
{
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    for (const auto& [id, p] : plugin.params)
    {
        std::fprintf(f, "%d\t%s\t%g\t%g\t%g\t%d\n", id, Plugin::patchKeys[id], p.def, p.min, p.max, p.isEnum ? 1 : 0);
    }
    std::fclose(f);
    std::printf("dumped %zu params to %s\n", plugin.params.size(), path);
    return 0;
}

static void playPhrase(Session& s, const std::string& phrase, int note)
{
    if (phrase == "pluck")
    {
        for (int offset : { 0, 7, 12, 3 })
        {
            s.noteOn(note + offset);
            s.render(0.25f);
            s.noteOff(note + offset);
            s.render(0.25f);
        }
        s.render(1.0f);
    }
    else if (phrase == "drum")
    {
        for (int hit = 0; hit < 4; ++hit)
        {
            s.noteOn(note);
            s.render(0.05f);
            s.noteOff(note);
            s.render(0.45f);
        }
        s.render(1.0f);
    }
    else
    {
        s.noteOn(note);
        s.render(2.5f);
        s.noteOff(note);
        s.render(1.5f);
    }
}

static int render(const Plugin& plugin, const char* listPath)
{
    std::ifstream list(listPath);
    std::string line;
    while (std::getline(list, line))
    {
        std::istringstream fields(line);
        std::string wav, phrase, note, values, assignment;
        if (!std::getline(fields, wav, '\t') || !std::getline(fields, phrase, '\t') || !std::getline(fields, note, '\t') ||
            !std::getline(fields, values))
        {
            continue;
        }
        // A preset's gain must not depend on which noise patch was previewed before it.
        stmlib::Random::Seed(0x21);
        Session s(plugin, {}, Session::Defaults::kShipped);
        std::istringstream assignments(values);
        while (std::getline(assignments, assignment, ';'))
        {
            const size_t eq = assignment.find('=');
            if (eq != std::string::npos)
            {
                s.setById(std::atoi(assignment.substr(0, eq).c_str()), std::strtof(assignment.substr(eq + 1).c_str(), nullptr));
            }
        }
        playPhrase(s, phrase, std::atoi(note.c_str()));

        float peak = 0;
        double sum = 0;
        bool finite = true;
        size_t sounding = 0;
        for (size_t i = 0; i < s.L.size(); ++i)
        {
            finite &= std::isfinite(s.L[i]) && std::isfinite(s.R[i]);
            const float a = std::max(std::fabs(s.L[i]), std::fabs(s.R[i]));
            peak = std::max(peak, a);
            if (a > 1e-3f)
            {
                sum += 0.5 * (double(s.L[i]) * s.L[i] + double(s.R[i]) * s.R[i]);
                ++sounding;
            }
        }
        writeWav(wav, s.L, s.R);
        std::printf("STAT\t%s\t%.5f\t%.5f\t%d\t%d\t%.3f\n", wav.c_str(), peak, sounding ? std::sqrt(sum / sounding) : 0.0, finite ? 1 : 0,
                    s.active() ? 0 : 1, double(sounding) / std::max<size_t>(1, s.L.size()));
    }
    return 0;
}

int main(int argc, char** argv)
{
    const Plugin& plugin = loadPlugin();
    if (argc == 3 && std::string(argv[1]) == "dump-params") return dumpParams(plugin, argv[2]);
    if (argc == 3 && std::string(argv[1]) == "render") return render(plugin, argv[2]);
    std::fprintf(stderr, "usage: macro_tool dump-params <out.tsv> | render <list.txt>\n");
    return 2;
}
