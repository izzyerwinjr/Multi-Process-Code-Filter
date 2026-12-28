# Multi-Process Code Filter

A C++ program that filters a list of codes so that no two kept codes differ by only one character. Duplicates and near-duplicates (one character changed) are removed, which keeps codes from being mistaken for each other after a single typo.

## What I used
- C++
- Multiple processes with `fork()`
- Pipes for passing data between processes
- `waitpid()` to clean up child processes

## How it works
1. The first code becomes the first filter process.
2. The main program sends every other code into that process through a pipe.
3. Each filter process throws out codes that are the same as its code or differ by only one character.
4. The first code that gets through starts a new filter process, connected by a new pipe. Later codes that get through are passed down the chain.
5. When all codes are sent, each process prints its code, and the program reports how many distinct codes were kept.

Codes of different lengths always count as distinct.

## How to run it
Requires Linux, WSL or GitHub Codespaces (uses `fork()` and pipes).

```
g++ -std=c++17 -o code_filter code_filter.cpp
./code_filter 1234 1235 1256 9999
```

## Example
For `./code_filter 1234 1235 1256 9999`:
- `1235` is removed because it is one character away from `1234`.
- `1234`, `1256` and `9999` are kept.

```
Finding maximally distinct codes...
Process: [id] my code is "9999"
Process: [id] my code is "1256"
Process: [id] my code is "1234"

3 distinct codes found (no two are one edit apart)
```
