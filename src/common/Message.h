// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef MESSAGE_H
#define MESSAGE_H

#include <map>
#include <string>
#include <vector>
#include <functional>
#include <stdarg.h>

class GmshClient;
struct Constant;
struct Expression;
struct Group;
namespace onelab {
  class client;
}

// a class to manage messages
class Message {
private:
  // current cpu number and total number of cpus
  static int _commRank, _commSize, _isCommWorld;
  static bool _localCpu;
  // error count
  static int _warningCount, _errorCount;
  // last PETSc error code
  static int _lastPETScError;
  // behavior on error (0: none, 1: exit, 2: throw exception)
  static int _exitOnError;
  // are we inside an adaptive time loop?
  // verbosity level (0: silent except fatal errors, 1: +errors, 2: +warnings,
  // 3: +direct+important info, 4: +info+progress, 5 (=normal): +cpu, 6:
  // +matinfo, 10: elementary matrices, 99: debug)
  static int _verbosity;
  // step (in %) of the progress meter and current progress %
  static int _progressMeterStep, _progressMeterCurrent;
  // report cpu time for each info message?
  static bool _infoCpu;
  // starting time (gettimeofday at startup)
  static double _startTime;
  // timers
  static std::map<std::string, double> _timers;
  // cumulative cpu/wall time and call count per named Resolution operation
  // (for -cpu)
  static std::map<std::string, double> _cpuOpTime, _wallOpTime;
  static std::map<std::string, int> _cpuOpCount;
  static std::string _cpuOpLastKey;
  static double _cpuOpLastCpu, _cpuOpLastWall;
  // communication with Gmsh
  static GmshClient *_client;
  // communication with onelab server
  static onelab::client *_onelabClient;
  // see Gather and Exchange
  static int _gather(const void *mine, int n, int size, bool allRanks,
                     const std::function<void *(int)> &space);
  static void _exchange(const void *mine, const std::vector<int> &scounts,
                        int size, std::vector<int> &rcounts,
                        const std::function<void *(int)> &space);

public:
  Message() {}
  static void Initialize(int argc, char **argv);
  // start the Python interpreter, if it is not running: on the first use of
  // Python, so that the processes that do not use it do not load it
  static void InitializePython();
  static void Finalize(bool finalizeMPI = true);
  static void Exit(int level);
  static int GetCommRank() { return _commRank; }
  static int GetCommSize() { return _commSize; }
  static void SetCommRank(int val) { _commRank = val; }
  static void SetCommSize(int val) { _commSize = val; }
  static void Barrier();
  // sends the list send[r] to each rank r, and returns in recv[r] the list
  // that each rank r sent to this one (all the ranks call it)
  template <class T>
  static void Exchange(const std::vector<std::vector<T> > &send,
                       std::vector<std::vector<T> > &recv)
  {
    const int np = GetCommSize();
    std::vector<int> scounts(np), rcounts;
    std::vector<T> mine, all;
    for(int r = 0; r < np; r++) {
      scounts[r] = (int)send[r].size();
      mine.insert(mine.end(), send[r].begin(), send[r].end());
    }
    _exchange(mine.data(), scounts, (int)sizeof(T), rcounts, [&](int total) {
      all.resize(total);
      return (void *)all.data();
    });
    recv.assign(np, std::vector<T>());
    for(int r = 0, k = 0; r < np; k += rcounts[r++])
      recv[r].assign(all.begin() + k, all.begin() + k + rcounts[r]);
  }
  // replaces the list v of each rank by the lists of all the ranks, one after
  // the other, on all the ranks (allRanks) or on the first rank only (and by
  // nothing on the others), and returns where the list of this rank starts in
  // it if allRanks (all the ranks call it)
  template <class T> static int Gather(std::vector<T> &v, bool allRanks)
  {
    std::vector<T> all;
    int first = _gather(v.data(), (int)v.size(), (int)sizeof(T), allRanks,
                        [&](int total) {
                          all.resize(total);
                          return (void *)all.data();
                        });
    v.swap(all);
    return first;
  }
  static void WriteParallelSections(FILE *stream, const char *fileName,
                                    std::string &section,
                                    std::vector<long long> *positions = NULL);
  static int GetIsCommWorld() { return _isCommWorld; }
  static void SetIsCommWorld(int val) { _isCommWorld = val; }
  // when true, Cpu() (hence Info() with _infoCpu) doesn't reduce its values over
  // the ranks, for messages that not all the ranks reach
  static bool GetLocalCpu() { return _localCpu; }
  static void SetLocalCpu(bool val) { _localCpu = val; }
  static int GetNumThreads();
  static void SetNumThreads(int num);
  static int GetMaxThreads();
  static int GetThreadNum();
  static void SetVerbosity(int val) { _verbosity = val; }
  static int GetVerbosity() { return _verbosity; }
  static void Fatal(const char *fmt, ...);
  static void Error(const char *fmt, ...);
  static void ResetErrorCounter() { _errorCount = 0; }
  static int GetErrorCount() { return _errorCount; }
  static void SetExitOnError(int val) { _exitOnError = val; }
  static void Warning(const char *fmt, ...);
  static void Info(const char *fmt, ...);
  static void Info(int level, const char *fmt, ...);
  static void Direct(const char *fmt, ...);
  static void Direct(int level, const char *fmt, ...);
  static void Check(const char *fmt, ...);
  static void Debug(const char *fmt, ...);
  static double GetWallClockTime();
  static void Cpu(const char *fmt, ...);
  static void Cpu(int level, bool printDate, bool printWallTime, bool printCpu,
                  bool printMem, bool printTraffic, const char *fmt, ...);
  static void ProgressMeter(int n, int N, const char *fmt, ...);
  static void ProgressMeter(int n, int N) { ProgressMeter(n, N, ""); }
  static void SetProgressMeterStep(int step) { _progressMeterStep = step; }
  static int GetProgressMeterStep() { return _progressMeterStep; }
  static void ResetProgressMeter()
  {
    if(!_commRank) _progressMeterCurrent = 0;
  }
  static void SetInfoCpu(bool val) { _infoCpu = val; }
  static bool GetInfoCpu() { return _infoCpu; }
  static void MarkOperationCpu(const std::string &key);
  static void PrintOperationCpuSummary();
  static void PrintErrorCounter(const char *title);
  static void SetLastPETScError(int ierr) { _lastPETScError = ierr; }
  static int GetLastPETScError() { return _lastPETScError; }
  static double &Timer(std::string str) { return _timers[str]; }
  static void PrintTimers();
  static void InitializeSocket(std::string sockname);
  static void FinalizeSocket();
  static bool UseSocket() { return _client ? true : false; }
  static void SendMergeFileRequest(const std::string &filename);
  static void SendOptionOnSocket(int num, std::string option);
  static void TestSocket();
  static void InitializeOnelab(std::string name, std::string sockname);
  static void FinalizeOnelab();
  static bool UseOnelab() { return _onelabClient ? true : false; }
  static std::string GetOnelabClientName();
  static void SetOnelabNumber(std::string name, double val);
  static void SetOnelabNumbers(std::string name, const std::vector<double> &val);
  static void SetOnelabString(std::string name, std::string val);
  static double GetOnelabNumber(std::string name, double defaultValue = 0.,
                                bool errorIfMissing = false);
  static std::string GetOnelabString(std::string name,
                                     const std::string &defaultValue = "",
                                     bool errorIfMissing = false);
  static void GetOnelabNumbers(std::string name, std::vector<double> &value,
                               bool errorIfMissing);
  static std::string GetOnelabAction();
  static void AddOnelabNumberChoice(std::string name,
                                    const std::vector<double> &value,
                                    const char *color = 0,
                                    const char *units = 0,
                                    const char *label = 0, bool visible = true,
                                    bool closed = false);
  static void AddOnelabStringChoice(std::string name, std::string kind,
                                    std::string value, bool updateValue = true,
                                    bool readOnly = false);
  typedef std::map<std::string, std::vector<double> > fmap;
  typedef std::map<std::string, std::vector<std::string> > cmap;
  static void ExchangeOnelabParameter(Constant *c, fmap &fopt, cmap &copt);
  static void UndefineOnelabParameter(const std::string &name);
};

// in this scope, messages may be reached by only some of the ranks
// A message that is given once per run: declare a static MessageOnce where the
// message is given,
//
//   static MessageOnce once;
//   if(once.first()) Message::Warning(...);
//
// All of them are armed again at the beginning of a run (MessageOnce::Reset).
class MessageOnce {
private:
  bool _done = false;
  static std::vector<MessageOnce *> &_all()
  {
    static std::vector<MessageOnce *> all;
    return all;
  }

public:
  MessageOnce() { _all().push_back(this); }
  bool first()
  {
    if(_done) return false;
    _done = true;
    return true;
  }
  static void Reset()
  {
    for(MessageOnce *once : _all()) once->_done = false;
  }
};

class MessageLocalCpu {
private:
  bool _previous;

public:
  MessageLocalCpu(bool on = true) : _previous(Message::GetLocalCpu())
  {
    if(on) Message::SetLocalCpu(true);
  }
  ~MessageLocalCpu() { Message::SetLocalCpu(_previous); }
};

#endif
