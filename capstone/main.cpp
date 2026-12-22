#include "dag.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void output(int fd, const std::string &s)
{
    Size done = 0;
    while (done < s.size()) {
        const auto n = write(fd, s.data() + done, s.size() - done);
        if (n > 0) done += static_cast<Size>(n);
        else if (n == 0 || errno != EINTR) break;
    }
}

static std::string decimal(Size n)
{
    std::string s;
    do { s.insert(s.begin(), static_cast<char>('0' + n % 10)); n /= 10; } while (n);
    return s;
}

static bool positive_number(const char *s, Size &n)
{
    n = 0;
    if (*s == '\0') return false;
    const Size max = static_cast<Size>(-1);
    for (; *s; ++s) {
        if (*s < '0' || *s > '9') return false;
        const Size digit = static_cast<Size>(*s - '0');
        if (n > (max - digit) / 10) return false;
        n = n * 10 + digit;
    }
    return n != 0;
}

struct RunningJobs {
    struct Entry { pid_t pid; Size index; };
    std::vector<Entry> jobs;

    ~RunningJobs()
    {
        for (const auto &job : jobs) kill(-job.pid, SIGKILL);
        for (const auto &job : jobs) {
            while (waitpid(job.pid, nullptr, 0) < 0 && errno == EINTR) {}
        }
    }
};

[[noreturn]] static void run_child(const Job &job)
{
    if (setpgid(0, 0) < 0) _exit(126);
    const int fd = open("/dev/null", O_RDONLY);
    if (fd < 0) _exit(126);
    if (fd != STDIN_FILENO) {
        if (dup2(fd, STDIN_FILENO) < 0) _exit(126);
        close(fd);
    }
    char shell[] = "sh", flag[] = "-c";
    char *args[] = {shell, flag, const_cast<char *>(job.command.c_str()), nullptr};
    execve("/bin/sh", args, environ);
    _exit(127);
}

static bool run(const std::vector<Job> &jobs, Size limit, std::string &error)
{
    std::vector<Size> pending, ready;
    for (Size i = 0; i < jobs.size(); ++i) {
        pending.push_back(jobs[i].dependencies.size());
        if (pending.back() == 0) ready.push_back(i);
    }

    Size head = 0, completed = 0;
    RunningJobs active;
    active.jobs.reserve(jobs.size() < limit ? jobs.size() : limit);

    while (completed < jobs.size()) {
        const bool can_start = head < ready.size() && active.jobs.size() < limit;
        int status = 0;
        pid_t pid = 0;
        if (!active.jobs.empty()) {
            do { pid = waitpid(-1, &status, can_start ? WNOHANG : 0); }
            while (pid < 0 && errno == EINTR);
            if (pid < 0) { error = "waitpid failed (errno " + decimal(errno) + ")"; return false; }
        }
        if (pid == 0) {
            if (!can_start) { error = "no runnable job in validated DAG"; return false; }
            const Size index = ready[head++];
            output(STDOUT_FILENO, "START " + jobs[index].id + "\n");
            const pid_t child = fork();
            if (child < 0) { error = "fork failed (errno " + decimal(errno) + ")"; return false; }
            if (child == 0) run_child(jobs[index]);
            active.jobs.push_back({child, index});
            // Parent and child both establish the group, closing the startup race.
            if (setpgid(child, child) < 0 && errno != EACCES && errno != ESRCH) {
                const int code = errno;
                kill(child, SIGKILL);
                error = "setpgid failed (errno " + decimal(code) + ")";
                return false;
            }
            continue;
        }

        Size entry = 0;
        while (entry < active.jobs.size() && active.jobs[entry].pid != pid) ++entry;
        if (entry == active.jobs.size()) { error = "unexpected child PID"; return false; }
        const Size index = active.jobs[entry].index;
        active.jobs[entry] = active.jobs.back();
        active.jobs.pop_back();
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            kill(-pid, SIGKILL);
            const std::string reason = WIFEXITED(status) ? "exit " + decimal(WEXITSTATUS(status)) :
                WIFSIGNALED(status) ? "signal " + decimal(WTERMSIG(status)) : "unexpected status";
            error = "FAIL " + jobs[index].id + " (" + reason + ")";
            return false;
        }
        output(STDOUT_FILENO, "DONE " + jobs[index].id + "\n");
        ++completed;
        for (Size next : jobs[index].successors) {
            if (--pending[next] == 0) ready.push_back(next);
        }
    }
    output(STDOUT_FILENO, "DAG complete\n");
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        output(STDERR_FILENO, std::string("Usage: ") + argv[0] + " config.yaml max_jobs\n");
        return 2;
    }
    Size limit;
    if (!positive_number(argv[2], limit)) {
        output(STDERR_FILENO, "max_jobs must be a positive integer\n");
        return 2;
    }
    std::vector<Job> jobs;
    std::string error;
    if (!load_graph(argv[1], jobs, error) || !run(jobs, limit, error)) {
        output(STDERR_FILENO, error + "\n");
        return 1;
    }
    return 0;
}
