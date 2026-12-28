#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace std;

// Writes every byte in a string to a pipe.
bool writeAll(int fd, const char *buffer, size_t length) {
    while (length > 0) {
        ssize_t written = write(fd, buffer, length);

        if (written < 0) {
            if (errno == EINTR) continue;
            return false;
        }

        buffer += written;
        length -= written;
    }

    return true;
}

// Codes are sent through pipes one per line.
bool writeCode(int fd, const string &code) {
    return writeAll(fd, code.c_str(), code.size()) &&
           writeAll(fd, "\n", 1);
}

// Returns false only when the pipe reaches EOF.
bool readCode(int fd, string &code) {
    code.clear();
    char ch;

    while (true) {
        ssize_t result = read(fd, &ch, 1);

        if (result == 0) {
            return !code.empty(); // EOF
        }

        if (result < 0) {
            if (errno == EINTR) continue;
            perror("read");
            exit(1);
        }

        if (ch == '\n') {
            return true;
        }

        code += ch;
    }
}

// A code is caught only when it has the same length and
// differs in zero or one character.
bool tooSimilar(const string &a, const string &b) {
    if (a.length() != b.length()) {
        return false;
    }

    int differences = 0;

    for (size_t i = 0; i < a.length(); i++) {
        if (a[i] != b[i]) {
            differences++;

            if (differences > 1) {
                return false;
            }
        }
    }

    return true; // duplicate (0) or one-character difference (1)
}

void filterProcess(const string &myCode, int inputFd, int reportFd) {
    // Tell the original parent that one filter process exists.
    char created = '1';
    writeAll(reportFd, &created, 1);

    int nextWriteFd = -1;
    pid_t childPid = -1;

    string incomingCode;

    while (readCode(inputFd, incomingCode)) {
        // Discard duplicates and codes one substitution away.
        if (tooSimilar(myCode, incomingCode)) {
            continue;
        }

        // The first code that gets through becomes a new filter.
        if (childPid == -1) {
            int nextPipe[2];

            if (pipe(nextPipe) == -1) {
                perror("pipe");
                exit(1);
            }

            childPid = fork();

            if (childPid < 0) {
                perror("fork");
                exit(1);
            }

            if (childPid == 0) {
                // Child owns the read end of this new pipe.
                close(nextPipe[1]);
                close(inputFd);

                filterProcess(incomingCode, nextPipe[0], reportFd);
                _exit(0);
            }

            // Parent owns the write end. The incoming code is now
            // stored by the child, so do NOT send it to the child.
            close(nextPipe[0]);
            nextWriteFd = nextPipe[1];
        } else {
            // Send later surviving codes farther down the pipeline.
            if (!writeCode(nextWriteFd, incomingCode)) {
                perror("write");
                exit(1);
            }
        }
    }

    close(inputFd);

    // Closing this end sends EOF to the next filter.
    if (nextWriteFd != -1) {
        close(nextWriteFd);
    }

    // Reap the next filter so there are no zombies.
    if (childPid != -1) {
        waitpid(childPid, nullptr, 0);
    }

    dprintf(STDOUT_FILENO,
            "Process: %ld my code is \"%s\"\n",
            static_cast<long>(getpid()),
            myCode.c_str());

    close(reportFd);
    _exit(0);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        cerr << "Usage: " << argv[0] << " CODE [CODE ...]\n";
        return 1;
    }

    cout << "\nFinding maximally distinct codes...\n";

    int firstPipe[2];
    int reportPipe[2];

    if (pipe(firstPipe) == -1 || pipe(reportPipe) == -1) {
        perror("pipe");
        return 1;
    }

    pid_t firstFilter = fork();

    if (firstFilter < 0) {
        perror("fork");
        return 1;
    }

    if (firstFilter == 0) {
        close(firstPipe[1]);
        close(reportPipe[0]);

        filterProcess(argv[1], firstPipe[0], reportPipe[1]);
    }

    // Original parent sends all remaining input codes.
    close(firstPipe[0]);
    close(reportPipe[1]);

    for (int i = 2; i < argc; i++) {
        if (!writeCode(firstPipe[1], argv[i])) {
            perror("write");
            return 1;
        }
    }

    // EOF begins traveling down the filter chain.
    close(firstPipe[1]);

    // Count each filter process that reported its creation.
    int distinctCount = 0;
    char marker;

    while (read(reportPipe[0], &marker, 1) > 0) {
        distinctCount++;
    }

    close(reportPipe[0]);
    waitpid(firstFilter, nullptr, 0);

    cout << "\n" << distinctCount
         << " distinct codes found (no two are one edit apart)\n";

    return 0;
}