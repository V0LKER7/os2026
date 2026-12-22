#include "dag.h"
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

static bool read_file(const char *path, std::string &text, std::string &error)
{
    const int fd = open(path, O_RDONLY);
    if (fd < 0) { error = std::string("cannot open ") + path; return false; }
    char buf[4096];
    for (;;) {
        const auto n = read(fd, buf, sizeof(buf));
        if (n > 0) text.append(buf, static_cast<Size>(n));
        else if (n == 0) break;
        else if (errno != EINTR) {
            close(fd); error = std::string("cannot read ") + path; return false;
        }
    }
    if (close(fd) < 0) { error = std::string("cannot close ") + path; return false; }
    if (text.find('\0') != std::string::npos) { error = "NUL in YAML file"; return false; }
    return true;
}

static bool space(char c) { return c == ' ' || c == '\t' || c == '\r'; }

static void skip_space(const std::string &s, Size &p)
{
    while (p < s.size() && space(s[p])) ++p;
}

static bool tail(const std::string &s, Size p)
{
    skip_space(s, p);
    return p == s.size() || s[p] == '#';
}

// Read one plain or quoted scalar in this schema's YAML subset.
static bool scalar(const std::string &s, Size &p, std::string &value, bool inline_list = false)
{
    skip_space(s, p);
    if (tail(s, p)) return false;
    if (s[p] == '\'' || s[p] == '"') {
        const char quote = s[p++];
        while (p < s.size()) {
            char c = s[p++];
            if (c == quote) {
                if (quote == '\'' && p < s.size() && s[p] == '\'') { value += c; ++p; }
                else return true;
            } else if (quote == '"' && c == '\\') {
                if (p == s.size()) return false;
                c = s[p++];
                if (c == 'n') c = '\n';
                else if (c == 'r') c = '\r';
                else if (c == 't') c = '\t';
                else if (c != '"' && c != '\\') return false;
                value += c;
            } else value += c;
        }
        return false;
    }
    const Size start = p;
    const char first = s[p];
    if (std::string("[{}]>,|&*!%@").find(first) != std::string::npos || first == '`') return false;
    if ((first == '-' || first == '?' || first == ':') &&
        (p + 1 == s.size() || space(s[p + 1]))) return false;
    while (p < s.size()) {
        const char c = s[p];
        if ((inline_list && (c == ',' || c == ']')) ||
            (c == '#' && (p == start || space(s[p - 1])))) break;
        if (c == ':' && (p + 1 == s.size() || space(s[p + 1]))) return false;
        ++p;
    }
    Size end = p;
    while (end > start && space(s[end - 1])) --end;
    value = s.substr(start, end - start);
    return !value.empty();
}

static bool identifier(const std::string &s)
{
    if (s.empty()) return false;
    for (char c : s) {
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    return true;
}

static bool inline_dependencies(const std::string &s, Size p, std::vector<std::string> &deps)
{
    skip_space(s, p);
    if (p == s.size() || s[p++] != '[') return false;
    for (;;) {
        skip_space(s, p);
        if (p < s.size() && s[p] == ']') return tail(s, p + 1);
        std::string name;
        if (!scalar(s, p, name, true) || !identifier(name)) return false;
        deps.push_back(name);
        skip_space(s, p);
        if (p < s.size() && s[p] == ']') return tail(s, p + 1);
        if (p == s.size() || s[p++] != ',') return false;
    }
}

static bool line_error(std::string &error, Size n, const std::string &message)
{
    std::string number;
    do { number.insert(number.begin(), static_cast<char>('0' + n % 10)); n /= 10; } while (n);
    error = "YAML line " + number + ": " + message;
    return false;
}

static Size find_job(const std::vector<Job> &jobs, const std::string &id)
{
    for (Size i = 0; i < jobs.size(); ++i) if (jobs[i].id == id) return i;
    return jobs.size();
}

static bool parse(const std::string &text, std::vector<Job> &jobs,
                  std::vector<std::vector<std::string>> &names, std::string &error)
{
    Size n = 0, pos = 0, job_indent = 0, field_indent = 0, list_indent = 0;
    bool root = false, seen_deps = false, block = false;
    while (pos < text.size()) {
        Size end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(pos, end - pos);
        pos = end < text.size() ? end + 1 : end;
        ++n;
        Size indent = 0;
        while (indent < line.size() && line[indent] == ' ') ++indent;
        if (tail(line, indent)) continue;
        if (line[indent] == '\t') return line_error(error, n, "use spaces for indentation");
        if (!root) {
            if (indent != 0 || line.compare(0, 5, "jobs:") != 0 || !tail(line, 5))
                return line_error(error, n, "expected jobs: at the root");
            root = true;
            continue;
        }
        if (indent == 0) return line_error(error, n, "expected an indented job");
        if (job_indent == 0) job_indent = indent;

        if (block && indent > field_indent) {
            if (list_indent == 0) list_indent = indent;
            if (indent != list_indent || line[indent] != '-' ||
                indent + 1 == line.size() || !space(line[indent + 1]))
                return line_error(error, n, "expected a dependency list item (- name)");
            Size p = indent + 1;
            std::string name;
            if (!scalar(line, p, name) || !identifier(name) || !tail(line, p))
                return line_error(error, n, "invalid dependency name");
            names.back().push_back(name);
            continue;
        }
        if (block && list_indent == 0) return line_error(error, n, "empty block list: use []");
        block = false;
        if (indent < job_indent) return line_error(error, n, "invalid job indentation");
        const Size colon = line.find(':', indent);
        if (colon == std::string::npos) return line_error(error, n, "expected key: value");
        const std::string key_text = line.substr(indent, colon - indent);
        Size key_pos = 0;
        std::string key;
        if (!scalar(key_text, key_pos, key)) return line_error(error, n, "invalid mapping key");
        skip_space(key_text, key_pos);
        if (key_pos != key_text.size()) return line_error(error, n, "invalid mapping key");
        Size p = colon + 1;
        if (p < line.size() && !space(line[p]))
            return line_error(error, n, "expected space after colon");

        if (indent == job_indent) {
            if (!identifier(key) || !tail(line, p)) return line_error(error, n, "expected a job ID and indented fields");
            if (find_job(jobs, key) != jobs.size()) return line_error(error, n, "duplicate job: " + key);
            jobs.push_back(Job{key, {}, {}, {}});
            names.push_back({});
            field_indent = 0;
            seen_deps = false;
        } else {
            if (jobs.empty()) return line_error(error, n, "expected a job before its fields");
            if (field_indent == 0) field_indent = indent;
            if (indent != field_indent) return line_error(error, n, "invalid field indentation");
            if (key == "command" && jobs.back().command.empty()) {
                std::string &command = jobs.back().command;
                if (!scalar(line, p, command) || !tail(line, p) ||
                    command.find_first_not_of(" \t\r\n") == std::string::npos)
                    return line_error(error, n, "command must be a nonempty supported scalar");
            } else if (key == "depends_on" && !seen_deps) {
                seen_deps = true;
                if (tail(line, p)) { block = true; list_indent = 0; }
                else if (!inline_dependencies(line, p, names.back()))
                    return line_error(error, n, "expected [name, ...] or an indented block list");
            } else return line_error(error, n, "unknown or repeated field: " + key);
        }
    }
    if (block && list_indent == 0) return line_error(error, n, "empty block list: use []");
    if (jobs.empty()) { error = "'jobs' must be a nonempty mapping"; return false; }
    for (Size i = 0; i < jobs.size(); ++i) {
        if (jobs[i].command.empty()) { error = jobs[i].id + ": command is required"; return false; }
        for (const auto &name : names[i]) {
            const Size dep = find_job(jobs, name);
            if (dep == jobs.size()) { error = jobs[i].id + ": unknown dependency " + name; return false; }
            for (Size previous : jobs[i].dependencies) {
                if (previous == dep) { error = jobs[i].id + ": duplicate dependency " + name; return false; }
            }
            jobs[i].dependencies.push_back(dep);
            jobs[dep].successors.push_back(i);
        }
    }
    return true;
}

static bool validate(const std::vector<Job> &jobs, std::string &error)
{
    std::vector<Size> pending, ready;
    bool has_finish = false;
    for (Size i = 0; i < jobs.size(); ++i) {
        pending.push_back(jobs[i].dependencies.size());
        if (pending.back() == 0) ready.push_back(i);
        if (jobs[i].successors.empty()) has_finish = true;
    }
    if (ready.empty()) { error = "cycle: no start jobs"; return false; }
    if (!has_finish) { error = "cycle: no finish jobs"; return false; }
    for (Size k = 0; k < ready.size(); ++k) {
        for (Size next : jobs[ready[k]].successors) {
            if (--pending[next] == 0) ready.push_back(next);
        }
    }
    if (ready.size() != jobs.size()) { error = "cycle in dependency graph"; return false; }

    std::vector<char> seen(jobs.size(), 0);
    std::vector<Size> component{0};
    seen[0] = 1;
    for (Size k = 0; k < component.size(); ++k) {
        const Job &job = jobs[component[k]];
        for (Size next : job.dependencies) {
            if (!seen[next]) { seen[next] = 1; component.push_back(next); }
        }
        for (Size next : job.successors) {
            if (!seen[next]) { seen[next] = 1; component.push_back(next); }
        }
    }
    if (component.size() != jobs.size()) { error = "dependency graph is disconnected"; return false; }
    return true;
}

bool load_graph(const char *path, std::vector<Job> &jobs, std::string &error)
{
    std::string text;
    std::vector<std::vector<std::string>> names;
    return read_file(path, text, error) && parse(text, jobs, names, error) && validate(jobs, error);
}
