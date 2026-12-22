#ifndef OS2026_DAG_H
#define OS2026_DAG_H

#include <string>
#include <vector>

using Size = decltype(sizeof(0));

struct Job {
    std::string id;
    std::string command;
    std::vector<Size> dependencies;
    std::vector<Size> successors;
};

bool load_graph(const char *path, std::vector<Job> &jobs, std::string &error);
#endif
