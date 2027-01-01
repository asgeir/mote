// The chaos test of the Lua API (design 0073): every function and method a script can
// reach, called in seeded sequences on one world, with arguments made from
// tests/chaos/api.lua and then made wrong. After each call it checks the invariants of
// D4; tests/chaos/main.lua makes the calls.

#include <mote/materials.h>
#include <mote/simulation.h>
#include <mote/world.h>

#include "chaos_options.h"

#include <catch2/catch_test_macros.hpp>
#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

const mote::Materials &standard()
{
    // The standard materials have no coatings: two, so that the coat functions are called
    // rightly too, one that grows and one that glows.
    static const mote::Materials materials = [] {
        mote::Materials m = mote::standard_materials();
        m.add_coating({ .name = "moss",
                        .colours = { mote::rgb(0, 200, 0) },
                        .grows_on = { "stone" },
                        .growth = 1 });
        m.add_coating({ .name = "lichen",
                        .colours = { mote::rgb(0, 0, 200) },
                        .grows_on = { "stone", "wood" },
                        .glow = { 1, 1, 1 } });
        return m;
    }();
    return materials;
}

std::string joined(const std::vector<std::string> &names)
{
    std::string out;
    for (const std::string &name : names)
        out += (out.empty() ? "" : ",") + name;
    return out;
}

/// The names the calls use, handed to the scripts as args.
std::map<std::string, std::string> chaos_names()
{
    std::vector<std::string> materials;
    std::vector<std::string> solids;
    for (const mote::MaterialDef &m : standard().all()) {
        materials.push_back(m.name);
        if (m.state == mote::State::solid)
            solids.push_back(m.name);
    }
    std::vector<std::string> coatings;
    for (const mote::CoatingDef &c : standard().coatings())
        coatings.push_back(c.name);
    std::vector<std::string> particles;
    for (const mote::ParticleDef &p : standard().particles())
        particles.push_back(p.name);
    return { { "materials", joined(materials) },
             { "solids", joined(solids) },
             { "coatings", joined(coatings) },
             { "particles", joined(particles) } };
}

/// A folder of the test's own, for the saves, removed at the end.
class Scratch
{
public:
    Scratch()
    {
        static std::atomic<int> next = 0;
        m_path = std::filesystem::temp_directory_path()
                / ("mote-chaos-" + std::to_string(next++) + "-"
                   + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::remove_all(m_path);
        std::filesystem::create_directories(m_path);
    }
    ~Scratch() { std::filesystem::remove_all(m_path); }
    Scratch(const Scratch &) = delete;
    Scratch &operator=(const Scratch &) = delete;
    const std::filesystem::path &path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

/// One call, as chaos.next() gave it: its entry's name, whether it is a ui function, and
/// its line of Lua.
struct Call
{
    std::string name;
    bool ui = false;
    std::string line;
};

Call parse(const std::string &given)
{
    const std::size_t a = given.find('\t');
    const std::size_t b = given.find('\t', a + 1);
    return { given.substr(0, a), given.substr(a + 1, b - a - 1) == "ui", given.substr(b + 1) };
}

/// A Lua string literal of `s`, long-bracketed so that nothing in it needs escaping.
std::string quoted(const std::string &s)
{
    std::string level;
    while (s.find("]" + level + "]") != std::string::npos)
        level += '=';
    return "[" + level + "[" + s + "]" + level + "]";
}

std::string short_name(const std::string &name)
{
    const std::size_t at = name.find_last_of(".:");
    return at == std::string::npos ? name : name.substr(at + 1);
}

/// What went wrong on a run: the call and the invariant, or nothing.
struct Failure
{
    std::size_t call = 0; ///< 1-based; 0 for the check before any call, or after all
    std::string invariant;
    std::string detail;
};

/// A Dear ImGui context for the ui calls' frames, destroyed however the run ends.
class ImGuiContext
{
public:
    ImGuiContext()
    {
        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        io.DisplaySize = ImVec2(640, 360);
        io.IniFilename = nullptr;
        unsigned char *pixels = nullptr;
        int width = 0;
        int height = 0;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    }
    ~ImGuiContext() { ImGui::DestroyContext(); }
    ImGuiContext(const ImGuiContext &) = delete;
    ImGuiContext &operator=(const ImGuiContext &) = delete;
};

/// Makes the call: "ok", or "error", a tab and the message. A ui call is made in on_ui, in
/// a frame (D7).
std::string make(mote::Simulation &simulation, const Call &call)
{
    const std::string args = quoted(call.name) + ", " + quoted(call.line);
    if (!call.ui)
        return simulation.lua("return chaos.run(" + args + ")");
    simulation.lua("chaos.ui_call = { " + args + " }");
    ImGui::NewFrame();
    simulation.ui();
    ImGui::Render();
    return simulation.lua("return chaos.ui_result or 'not called'");
}

/// Invariant 7: the world, saved and read back, is the same world.
std::optional<Failure> round_trip(mote::Simulation &simulation, const std::filesystem::path &folder)
{
    const auto bytes = [](const std::filesystem::path &file) {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    const std::filesystem::path a = folder / "a.world";
    const std::filesystem::path b = folder / "b.world";
    simulation.write_world(a);
    std::string error;
    if (!simulation.read_world(a, &error))
        return Failure{ 0, "7: a saved world reads back", error };
    simulation.write_world(b);
    if (bytes(a) != bytes(b))
        return Failure{ 0, "7: a saved world reads back the same", "the files differ" };
    return std::nullopt;
}

/// A run of `calls` calls for `seed` (D3's Design). With `lines`, those calls are made in
/// place of new ones, for cutting down and replaying (D6). Every call made is written to
/// `replay` first, if given, so that a crash leaves it behind.
class Run
{
public:
    explicit Run(std::uint64_t seed) : m_seed(seed) { }

    std::optional<Failure> go(std::size_t calls, const std::vector<Call> *lines = nullptr,
                              const std::filesystem::path *replay = nullptr)
    {
        const Scratch saves;
        mote::Simulation simulation(standard(), 4, 2, m_seed, MOTE_CHAOS_DIR);
        simulation.set_saves_folder(saves.path());
        simulation.set_args(chaos_names());
        if (!simulation.start())
            return Failure{ 0, "start", simulation.script_status().last_error };
        simulation.lua("chaos.setup(" + std::to_string(m_seed) + ")");
        std::ofstream out;
        if (replay != nullptr) {
            out.open(*replay);
            out << "seed " << m_seed << "\n";
        }
        const ImGuiContext context;
        const std::size_t n = lines != nullptr ? lines->size() : calls;
        for (std::size_t i = 0; i < n; ++i) {
            const Call call =
                    lines != nullptr ? (*lines)[i] : parse(simulation.lua("return chaos.next()"));
            m_made.push_back(call);
            if (replay != nullptr) { // flushed, so that a crash in the call leaves it
                out << call.name << "\t" << (call.ui ? "ui" : "") << "\t" << call.line << '\n'
                    << std::flush;
            }
            if (std::optional<Failure> f = check(simulation, call, i, n))
                return f;
        }
        return round_trip(simulation, saves.path());
    }

    const std::vector<Call> &made() const { return m_made; }
    /// For each entry, the calls that returned and the calls that failed.
    const std::map<std::string, std::pair<int, int>> &tally() const { return m_tally; }
    /// For each entry, the last error a call of it gave.
    const std::map<std::string, std::string> &errors() const { return m_errors; }

private:
    /// Makes call `i` of `n`, and checks invariants 2 to 6 after it (D4).
    std::optional<Failure> check(mote::Simulation &simulation, const Call &call, std::size_t i,
                                 std::size_t n)
    {
        const std::uint64_t errors = simulation.script_status().errors;
        const std::uint64_t reads = simulation.script_status().reads;
        const std::string result = make(simulation, call);
        const bool failed = result.starts_with("error\t");
        ++(failed ? m_tally[call.name].second : m_tally[call.name].first);
        if (result != "ok")
            m_errors[call.name] = result + "  <-  " + call.line;
        // Invariant 2: the call returns, or raises a Lua error, which isn't reported.
        if (result != "ok" && !failed)
            return Failure{ i + 1, "2: the call returns or raises a Lua error", result };
        if (simulation.script_status().errors != errors) {
            return Failure{ i + 1, "2: the scripts' error count is unchanged",
                            simulation.script_status().last_error };
        }
        // Invariant 3: an error names the function.
        if (failed && result.find(short_name(call.name)) == std::string::npos)
            return Failure{ i + 1, "3: an error names the function", result.substr(6) };
        // Invariant 4: the world steps a tick with no error.
        simulation.step();
        if (simulation.script_status().errors != errors) {
            return Failure{ i + 1, "4: the world steps a tick with no error",
                            simulation.script_status().last_error };
        }
        // A save read, in the step, runs main.lua again: the runner starts afresh.
        if (simulation.script_status().reads != reads)
            simulation.lua("chaos.resume(" + std::to_string(m_seed * 1'000'003 + i) + ")");
        // Invariants 5 and 6: the world is whole; the cells are added up now and then.
        const bool cells = (i + 1) % 50 == 0 || i + 1 == n;
        const std::string whole = simulation.lua(std::string("return chaos.check(")
                                                 + (cells ? "true" : "false") + ")");
        if (!whole.empty()) {
            return Failure{ i + 1,
                            cells ? "5 and 6: the world is whole"
                                  : "5: the world's numbers are finite",
                            whole };
        }
        return std::nullopt;
    }

    std::uint64_t m_seed;
    std::vector<Call> m_made;
    std::map<std::string, std::pair<int, int>> m_tally;
    std::map<std::string, std::string> m_errors;
};

/// A run, with an exception from the runner itself as a failure too.
std::optional<Failure> attempt(Run &run, std::size_t calls,
                               const std::vector<Call> *lines = nullptr,
                               const std::filesystem::path *replay = nullptr)
{
    try {
        return run.go(calls, lines, replay);
    } catch (const std::exception &e) {
        return Failure{ run.made().size(), "the runner's own", e.what() };
    }
}

/// The calls cut down (D6): as few as `fails` still holds for, found by dropping halves of
/// them, then quarters, and so on to one at a time.
template <typename Fails>
std::vector<Call> shortest(std::vector<Call> calls, const Fails &fails)
{
    for (std::size_t chunk = calls.size() / 2; chunk >= 1; chunk /= 2) {
        for (std::size_t at = 0; at < calls.size();) {
            std::vector<Call> tried = calls;
            const std::size_t end = std::min(at + chunk, tried.size());
            tried.erase(tried.begin() + static_cast<std::ptrdiff_t>(at),
                        tried.begin() + static_cast<std::ptrdiff_t>(end));
            if (fails(tried)) {
                calls = std::move(tried);
            } else {
                at += chunk;
            }
        }
    }
    return calls;
}

/// The calls cut down to as few as still fail the same invariant.
std::vector<Call> cut(std::uint64_t seed, std::vector<Call> calls, const Failure &failure)
{
    // The calls after the failing one play no part.
    if (failure.call > 0 && failure.call < calls.size())
        calls.resize(failure.call);
    return shortest(std::move(calls), [&](const std::vector<Call> &tried) {
        Run run(seed);
        const std::optional<Failure> f = attempt(run, 0, &tried);
        return f && f->invariant == failure.invariant;
    });
}

/// The entries api.lua marks `fails`, which no call can get through.
const std::set<std::string> &fails_only()
{
    static const std::set<std::string> names = [] {
        const Scratch saves;
        mote::Simulation simulation(standard(), 4, 2, 1, MOTE_CHAOS_DIR);
        simulation.set_saves_folder(saves.path());
        simulation.set_args(chaos_names());
        if (!simulation.start())
            throw std::runtime_error(simulation.script_status().last_error);
        std::set<std::string> out;
        std::istringstream list(simulation.lua("return chaos.fails_only()"));
        std::string name;
        while (std::getline(list, name, ','))
            out.insert(name);
        return out;
    }();
    return names;
}

/// A file of calls, as a run writes them and --replay reads them: "-- " lines are notes,
/// then "seed N", then a call a line, its entry's name, "ui" or nothing, and its Lua,
/// with tabs between.
void write_calls(const std::filesystem::path &file, std::uint64_t seed,
                 const std::vector<Call> &calls, const std::string &note = "")
{
    std::ofstream out(file);
    if (!note.empty())
        out << "-- " << note << "\n";
    out << "seed " << seed << "\n";
    for (const Call &call : calls)
        out << call.name << "\t" << (call.ui ? "ui" : "") << "\t" << call.line << "\n";
}

std::pair<std::uint64_t, std::vector<Call>> read_calls(const std::filesystem::path &file)
{
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("can't read " + file.string());
    std::uint64_t seed = 0;
    std::vector<Call> calls;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line.starts_with("--"))
            continue;
        if (line.starts_with("seed ")) {
            seed = std::stoull(line.substr(5));
        } else {
            calls.push_back(parse(line));
        }
    }
    return { seed, calls };
}

std::string describe(std::uint64_t seed, const Failure &f, const std::vector<Call> &calls)
{
    std::ostringstream out;
    out << "seed " << seed << ", call " << f.call << ": invariant " << f.invariant << "\n"
        << f.detail << "\n-- " << calls.size() << " calls, after chaos.setup(" << seed
        << "), cut down:\n";
    for (const Call &call : calls)
        out << call.line << (call.ui ? " -- in on_ui" : "") << "\n";
    return out.str();
}

/// Runs the seeds, and fails with the first that fails, cut down.
void run_seeds(std::uint64_t from, std::uint64_t count, bool through)
{
    const std::filesystem::path written = std::filesystem::temp_directory_path()
            / ("mote-chaos-calls-" + std::to_string(reinterpret_cast<std::uintptr_t>(&from))
               + ".txt");
    // A crash ends the process: this says where its calls are, for --cut.
    INFO("the calls are written to " << written.string() << " as they are made");
    std::map<std::string, std::pair<int, int>> tally;
    std::map<std::string, std::string> errors;
    for (std::uint64_t seed = from; seed < from + count; ++seed) {
        Run run(seed);
        const std::optional<Failure> failure = attempt(run, 500, nullptr, &written);
        if (failure) {
            const std::vector<Call> calls = cut(seed, run.made(), *failure);
            Run again(seed);
            const Failure last = attempt(again, 0, &calls).value_or(*failure);
            FAIL(describe(seed, last, calls));
        }
        for (const auto &[name, counts] : run.tally()) {
            tally[name].first += counts.first;
            tally[name].second += counts.second;
        }
        for (const auto &[name, error] : run.errors())
            errors[name] = error;
    }
    std::filesystem::remove(written);
    if (!through)
        return;
    // Each function is called rightly as well as wrongly: an entry whose kinds are wrong
    // would test only its argument checks. An entry marked `fails` can only fail.
    std::vector<std::string> never;
    for (const auto &[name, counts] : tally) {
        if (counts.first == 0 && !fails_only().contains(name))
            never.push_back(name + ", which gave " + errors[name]);
    }
    INFO("never returned: " << joined(never));
    CHECK(never.empty());
}

} // namespace

TEST_CASE("the chaos test's list has an entry for every function a script can reach, and no "
          "other",
          "[chaos]")
{
    const Scratch saves;
    mote::Simulation simulation(standard(), 4, 2, 1, MOTE_CHAOS_DIR);
    simulation.set_saves_folder(saves.path());
    simulation.set_args(chaos_names());
    REQUIRE(simulation.start());
    const std::string problems = simulation.lua("return chaos.compare()");
    INFO(problems);
    CHECK(problems.empty());
}

TEST_CASE("every function of the Lua API, called wrongly in seeded sequences, is an error and "
          "leaves the world whole",
          "[chaos]")
{
    run_seeds(1, 20, true);
    if (mote::chaos::options.seeds > 0) {
        run_seeds(static_cast<std::uint64_t>(mote::chaos::options.from),
                  static_cast<std::uint64_t>(mote::chaos::options.seeds), false);
    }
}

TEST_CASE("the calls the chaos test once failed on, kept, pass", "[chaos]")
{
    const std::filesystem::path kept = std::filesystem::path(MOTE_CHAOS_DIR) / "kept";
    int files = 0;
    for (const auto &entry : std::filesystem::directory_iterator(kept)) {
        if (entry.path().extension() != ".calls")
            continue;
        ++files;
        const auto [seed, calls] = read_calls(entry.path());
        Run run(seed);
        const std::optional<Failure> failure = attempt(run, 0, &calls);
        INFO(entry.path().filename().string());
        if (failure)
            FAIL_CHECK(describe(seed, *failure, calls));
    }
    CHECK(files > 0);
}

TEST_CASE("the chaos test replays calls from a file, and cuts them down", "[.chaos-replay]")
{
    const auto [seed, calls] = read_calls(mote::chaos::options.replay);
    Run run(seed);
    const std::optional<Failure> failure = attempt(run, 0, &calls);
    if (!failure)
        return;
    if (mote::chaos::options.no_cut)
        FAIL(describe(seed, *failure, calls));
    const std::vector<Call> shorter = cut(seed, calls, *failure);
    Run again(seed);
    FAIL(describe(seed, attempt(again, 0, &shorter).value_or(*failure), shorter));
}

TEST_CASE("the chaos test cuts down calls that crash, each try in a process of its own",
          "[.chaos-cut]")
{
    const std::filesystem::path file = mote::chaos::options.cut;
    auto read = read_calls(file);
    const std::uint64_t seed = read.first;
    std::vector<Call> calls = std::move(read.second);
    const std::filesystem::path tried = file.string() + ".try";
    const auto crashes = [&](const std::vector<Call> &c) {
        write_calls(tried, seed, c);
        const std::string command = "\"" + mote::chaos::options.program + "\" --no-cut --replay \""
                + tried.string() + "\" > /dev/null 2>&1";
        // Our own program, on a file of ours, from one thread.
        // NOLINTNEXTLINE(bugprone-command-processor,cert-env33-c,concurrency-mt-unsafe)
        return std::system(command.c_str()) != 0;
    };
    REQUIRE(crashes(calls));
    calls = shortest(std::move(calls), crashes);
    std::filesystem::remove(tried);
    const std::filesystem::path out = file.string() + ".cut";
    write_calls(out, seed, calls);
    std::ostringstream lua;
    for (const Call &call : calls)
        lua << call.line << (call.ui ? " -- in on_ui" : "") << "\n";
    WARN(calls.size() << " calls still fail, written to " << out.string() << ":\n" << lua.str());
}
