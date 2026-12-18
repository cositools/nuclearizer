/*
 * UTNSubModuleACSTrigger.cxx
 *
 * Copyright (C) by Andreas Zoglauer.
 * All rights reserved.
 *
 * Please see the source-file for the copyright-notice.
 *
 */


// Standard libs:
#include <cstdio>
#include <functional>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
using namespace std;

// ROOT:
#include "TSystem.h"

// MEGAlib:
#include "MGlobal.h"
#include "MUnitTest.h"
#include "MXmlNode.h"
#include "MTime.h"

// Nuclearizer:
#include "MSubModuleACSTrigger.h"
#include "MReadOutAssembly.h"
#include "MDEECrystalHit.h"


//! Unit test class for MSubModuleACSTrigger
class UTNSubModuleACSTrigger : public MUnitTest
{
 public:
  //! Default constructor
  UTNSubModuleACSTrigger() : MUnitTest("UTNSubModuleACSTrigger") {}
  //! Default destructor
  virtual ~UTNSubModuleACSTrigger() {}

  //! Run all tests
  virtual bool Run();

 private:
  //! Test the defaults, the setters/getters and the XML configuration
  bool TestDefaults();
  //! Test the Initialize() error paths
  bool TestInitialize();
  //! Test the veto after an ACS hit
  bool TestVeto();
  //! Test the ACS dead time
  bool TestDeadTime();
  //! Test the ACS detector to panel assignment
  bool TestPanels();

  //! Write the dead time file and return its name
  MString WriteDeadtimeFile();
  //! Initialize a module with the standard file
  bool InitializeStandard(MSubModuleACSTrigger& M);
  //! Analyze an event at the given time with an optional ACS hit
  void Analyze(MSubModuleACSTrigger& M, double Time, const MString& DetectorID = "", int CrystalID = 0, double Energy = 500.0);
  //! Run a function in a child process; returns true if the child exited normally with the function returning true
  bool RunInChild(function<bool()> Function);
};


////////////////////////////////////////////////////////////////////////////////


bool UTNSubModuleACSTrigger::Run()
{
  bool Passed = true;

  Passed = TestDefaults() && Passed;
  Passed = TestInitialize() && Passed;
  Passed = TestVeto() && Passed;
  Passed = TestDeadTime() && Passed;
  Passed = TestPanels() && Passed;

  Summarize();

  return Passed;
}


////////////////////////////////////////////////////////////////////////////////


MString UTNSubModuleACSTrigger::WriteDeadtimeFile()
{
  // ACS: 1 us per channel, 5 us pulse duration, 1 us before, 2 us after, 0.5 us veto window extension
  MString C;
  C += "# strip: window, per channel, delay 1, delay 2, fast clear\n";
  C += "1e-6 2e-6 3e-6 4e-6 5e-6\n";
  C += "# ACS: per channel, pulse duration, delay before, delay after, veto window delta\n";
  C += "1e-6 5e-6 1e-6 2e-6 0.5e-6\n";
  MString FileName = GetTemporaryFileName("ACS.deadtime.txt");
  if (WriteTextFile(FileName, C) == false) return "";
  return FileName;
}


////////////////////////////////////////////////////////////////////////////////


bool UTNSubModuleACSTrigger::InitializeStandard(MSubModuleACSTrigger& M)
{
  MString FileName = WriteDeadtimeFile();
  if (FileName == "") return false;
  M.SetDeadtimeFileName(FileName);
  int OldVerbosity = g_Verbosity;
  g_Verbosity = c_Quiet;
  bool Result = M.Initialize();
  g_Verbosity = OldVerbosity;
  return Result;
}


////////////////////////////////////////////////////////////////////////////////


void UTNSubModuleACSTrigger::Analyze(MSubModuleACSTrigger& M, double Time, const MString& DetectorID, int CrystalID, double Energy)
{
  MReadOutAssembly E;
  E.SetTimeUTC(MTime(Time));
  if (DetectorID != "") {
    MDEECrystalHit C;
    C.m_DetectorID = DetectorID;
    C.m_CrystalID = CrystalID;
    C.m_Energy = Energy;
    C.m_ROE.SetDetectorID(DetectorID);
    E.AddDEECrystalHit(C);
  }
  M.Clear();
  int OldVerbosity = g_Verbosity;
  g_Verbosity = c_Quiet;
  M.AnalyzeEvent(&E);
  g_Verbosity = OldVerbosity;
}


////////////////////////////////////////////////////////////////////////////////


bool UTNSubModuleACSTrigger::TestDefaults()
{
  bool Passed = true;

  MSubModuleACSTrigger M;
  Passed = EvaluateFalse("HasACSVeto()", "default", "No veto by default", M.HasACSVeto()) && Passed;
  Passed = EvaluateFalse("IsACSDead()", "default", "The ACS is not dead by default", M.IsACSDead()) && Passed;
  Passed = Evaluate("GetACSHitCounts()", "default", "No ACS hits", M.GetACSHitCounts(), 0) && Passed;
  Passed = Evaluate("GetBGOHitsErased()", "default", "No erased hits", M.GetBGOHitsErased(), 0) && Passed;
  Passed = EvaluateNear("GetTotalACSDeadtime()", "panel 0", "No dead time", M.GetTotalACSDeadtime(0), 0.0, 1e-15) && Passed;
  Passed = EvaluateNear("GetTotalACSDeadtime()", "panel 6", "An invalid panel returns 0", M.GetTotalACSDeadtime(6), 0.0, 1e-15) && Passed;
  Passed = EvaluateNear("GetACSDeadTimeEnd()", "default", "The dead time end is 0", M.GetACSDeadTimeEnd().GetAsDouble(), 0.0, 1e-15) && Passed;
  Passed = Evaluate("GetDeadtimeFileName()", "default", "The default file name is empty", M.GetDeadtimeFileName(), MString("")) && Passed;
  M.SetDeadtimeFileName("dt.txt");
  Passed = Evaluate("SetDeadtimeFileName/GetDeadtimeFileName", "dt.txt", "Returns the set name", M.GetDeadtimeFileName(), MString("dt.txt")) && Passed;

  // The dead time file is stored by MModuleDEESMEX, the sub module adds nothing
  MXmlNode* Node = new MXmlNode(nullptr, "DEE");
  Passed = EvaluateTrue("CreateXmlConfiguration()", "mother node", "The mother node is returned", M.CreateXmlConfiguration(Node) == Node) && Passed;
  Passed = EvaluateTrue("ReadXmlConfiguration()", "mother node", "ReadXmlConfiguration returns true", M.ReadXmlConfiguration(Node)) && Passed;
  delete Node;

  return Passed;
}


////////////////////////////////////////////////////////////////////////////////


bool UTNSubModuleACSTrigger::TestInitialize()
{
  bool Passed = true;

  MString Short = GetTemporaryFileName("short.txt");
  bool ShortWritten = WriteTextFile(Short, "# strip\n1 2 3 4 5\n");
  MString Wrong = GetTemporaryFileName("wrong.txt");
  bool WrongWritten = WriteTextFile(Wrong, "# strip\n1 2 3 4 5\n# ACS\n1 2 3\n");
  Passed = EvaluateTrue("Initialize()", "file without ACS rows", "The fixture file can be written", ShortWritten) && Passed;
  Passed = EvaluateTrue("Initialize()", "ACS row with 3 values", "The fixture file can be written", WrongWritten) && Passed;

  // MParser reports the missing file via merr
  int OldVerbosity = g_Verbosity;
  g_Verbosity = c_Quiet;
  DisableDefaultStreams();
  MSubModuleACSTrigger NoFile;
  bool NoFileResult = NoFile.Initialize();
  MSubModuleACSTrigger Missing;
  Missing.SetDeadtimeFileName(GetTemporaryFileName("missing.txt"));
  bool MissingResult = Missing.Initialize();
  MSubModuleACSTrigger ShortFile;
  ShortFile.SetDeadtimeFileName(Short);
  bool ShortResult = ShortFile.Initialize();
  MSubModuleACSTrigger WrongFile;
  WrongFile.SetDeadtimeFileName(Wrong);
  bool WrongResult = WrongFile.Initialize();
  EnableDefaultStreams();
  g_Verbosity = OldVerbosity;

  Passed = EvaluateFalse("Initialize()", "no dead time file configured", "Initialize returns false", NoFileResult) && Passed;
  Passed = EvaluateFalse("Initialize()", "missing file", "Initialize returns false", MissingResult) && Passed;
  Passed = EvaluateFalse("Initialize()", "file without ACS rows", "Initialize returns false", ShortResult) && Passed;
  Passed = EvaluateFalse("Initialize()", "ACS row with 3 values", "Initialize returns false", WrongResult) && Passed;

  for (const MString& Token : { MString("invalid"), MString("0.5e-6junk") }) {
    MString FileName = GetTemporaryFileName("nonnumeric.txt");
    if (WriteTextFile(FileName, MString("# strip\n1 2 3 4 5\n# ACS\n1e-6 5e-6 1e-6 2e-6 ") + Token + "\n") == false) return false;
    MSubModuleACSTrigger Invalid;
    Invalid.SetDeadtimeFileName(FileName);
    Passed = EvaluateFalse("Initialize()", Token, "A five-token row with an invalid number is rejected", Invalid.Initialize()) && Passed;
  }

  MSubModuleACSTrigger Good;
  Passed = EvaluateTrue("Initialize()", "valid file", "Initialize succeeds", InitializeStandard(Good)) && Passed;

  return Passed;
}


////////////////////////////////////////////////////////////////////////////////


bool UTNSubModuleACSTrigger::TestVeto()
{
  bool Passed = true;

  MSubModuleACSTrigger M;
  if (InitializeStandard(M) == false) {
    return EvaluateTrue("Initialize()", "valid file", "Initialize succeeds", false);
  }

  // ACS hit at 100 s in X0 crystal 3: dead time 1 + 2 * 1 + 2 = 5 us (equal to the pulse duration)
  Analyze(M, 100.0, "X0", 3);
  Passed = EvaluateTrue("HasACSVeto()", "ACS hit", "The ACS hit vetoes its own event", M.HasACSVeto()) && Passed;
  Passed = EvaluateNear("GetACSVetoTime()", "ACS hit", "The veto time is the ACS hit time", M.GetACSVetoTime().GetAsDouble(), 100.0, 1e-9) && Passed;
  Passed = EvaluateNear("GetACSDeadTimeEnd()", "ACS hit", "The ACS dead time ends 5 us after the hit", M.GetACSDeadTimeEnd().GetAsDouble(), 100.0 + 5e-6, 2e-9) && Passed;
  Passed = Evaluate("GetACSHitCounts()", "ACS hit", "One ACS hit is counted", M.GetACSHitCounts(), 1) && Passed;

  // GeD event 3 us later: within dead time + veto window extension
  Analyze(M, 100.000003);
  Passed = EvaluateTrue("HasACSVeto()", "GeD event 3 us after the ACS hit", "The event is vetoed", M.HasACSVeto()) && Passed;

  // GeD event 5.2 us later: still within the 0.5 us veto window extension
  Analyze(M, 100.0000052);
  Passed = EvaluateTrue("HasACSVeto()", "GeD event 5.2 us after the ACS hit", "The event is vetoed by the extended veto window", M.HasACSVeto()) && Passed;

  // GeD event 10 us later: no veto
  Analyze(M, 100.00001);
  Passed = EvaluateFalse("HasACSVeto()", "GeD event 10 us after the ACS hit", "The event is not vetoed", M.HasACSVeto()) && Passed;

  // ACS hit below the threshold does not create a veto
  MSubModuleACSTrigger T;
  Passed = EvaluateTrue("Initialize()", "valid file, below threshold test", "Initialize succeeds", InitializeStandard(T)) && Passed;
  Analyze(T, 200.0, "X0", 3, -5.0);
  Passed = EvaluateFalse("HasACSVeto()", "ACS hit below threshold", "A hit below threshold does not veto", T.HasACSVeto()) && Passed;

  return Passed;
}


////////////////////////////////////////////////////////////////////////////////


bool UTNSubModuleACSTrigger::TestDeadTime()
{
  bool Passed = true;

  MSubModuleACSTrigger M;
  if (InitializeStandard(M) == false) {
    return EvaluateTrue("Initialize()", "valid file", "Initialize succeeds", false);
  }

  Analyze(M, 100.0, "X0", 3);
  // Second crystal within the 1 us coincidence: 4 channels -> 1 + 4 + 2 = 7 us
  Analyze(M, 100.0000005, "X0", 4);
  Passed = EvaluateNear("GetACSDeadTimeEnd()", "second crystal in coincidence", "The dead time is extended to 7 us", M.GetACSDeadTimeEnd().GetAsDouble(), 100.0 + 7e-6, 2e-9) && Passed;
  Passed = EvaluateFalse("IsACSDead()", "second crystal in coincidence", "The ACS is not dead for a coincident hit", M.IsACSDead()) && Passed;

  // Third hit within the dead time: erased
  Analyze(M, 100.000003, "X0", 5);
  Passed = EvaluateTrue("IsACSDead()", "hit within dead time", "The ACS is dead", M.IsACSDead()) && Passed;
  Passed = Evaluate("GetBGOHitsErased()", "hit within dead time", "One hit is erased", M.GetBGOHitsErased(), 1) && Passed;

  Analyze(M, 100.0000065);
  Passed = EvaluateTrue("HasACSVeto()", "6.5 us after the first hit", "The extended window still vetoes", M.HasACSVeto()) && Passed;
  Analyze(M, 100.0000076);
  Passed = EvaluateFalse("HasACSVeto()", "after the extended window", "The veto expires", M.HasACSVeto()) && Passed;

  // Fourth hit after the dead time: the previous 7 us are accumulated
  Analyze(M, 100.001, "X0", 3);
  Passed = EvaluateNear("GetTotalACSDeadtime()", "panel 0 after a new hit", "The total dead time of panel 0 is 7 us", M.GetTotalACSDeadtime(0), 7e-6, 1e-12) && Passed;
  Passed = Evaluate("GetACSHitCounts()", "four hits", "Four ACS hits are counted", M.GetACSHitCounts(), 4) && Passed;

  // Finalize() prints the run statistics at info verbosity; stdout of the child process is discarded
  bool FinalizeOK = RunInChild([&M]() -> bool {
    if (freopen("/dev/null", "w", stdout) == nullptr) return false;
    g_Verbosity = c_Info;
    M.Finalize();
    return true;
  });
  Passed = EvaluateTrue("Finalize()", "after four hits, info verbosity", "Finalize prints the statistics without crashing", FinalizeOK) && Passed;

  // A new run starts without the dead time of the previous run
  M.Finalize();
  Passed = EvaluateTrue("Initialize()", "after Finalize", "A second Initialize succeeds", InitializeStandard(M)) && Passed;
  Analyze(M, 100.001 + 1e-6, "X0", 4);
  Passed = EvaluateFalse("IsACSDead()", "first hit of a new run", "The dead time of the previous run does not carry over", M.IsACSDead()) && Passed;

  return Passed;
}


////////////////////////////////////////////////////////////////////////////////


bool UTNSubModuleACSTrigger::RunInChild(function<bool()> Function)
{
  cout.flush();
  mout.flush();

  pid_t Pid = fork();
  if (Pid < 0) return false;

  if (Pid == 0) {
    // A crash is a possible outcome here: without ROOT's handlers it ends the child without a stack trace
    gSystem->ResetSignals();
    // Time-out of the child process in seconds
    const unsigned int ChildTimeout = 60;
    alarm(ChildTimeout);
    bool Result = Function();
    _exit(Result == true ? 0 : 1);
  }

  int Status = 0;
  if (waitpid(Pid, &Status, 0) != Pid) return false;
  if (WIFEXITED(Status) == false) return false;
  return WEXITSTATUS(Status) == 0;
}


////////////////////////////////////////////////////////////////////////////////


bool UTNSubModuleACSTrigger::TestPanels()
{
  bool Passed = true;

  // Each known ACS detector is assigned to a panel and creates a veto
  vector<MString> Detectors = { "X0", "X1", "Y0", "Y1", "D0", "D1" };
  for (const MString& D : Detectors) {
    MSubModuleACSTrigger M;
    Passed = EvaluateTrue("Initialize()", MString("valid file, ACS detector ") + D, "Initialize succeeds", InitializeStandard(M)) && Passed;
    Analyze(M, 300.0, D, 0);
    Passed = EvaluateTrue("AnalyzeEvent()", MString("ACS detector ") + D, "A hit creates a veto", M.HasACSVeto()) && Passed;
  }

  // Each D crystal shares its X panel but must count as a distinct readout crystal.
  for (int Side = 0; Side < 2; ++Side) {
    MSubModuleACSTrigger M;
    if (!InitializeStandard(M)) return EvaluateTrue("Initialize()", "X/D coincidence", "Initialize succeeds", false);
    Analyze(M, 300.0, MString("X") + Side, 0);
    Analyze(M, 300.0000005, MString("D") + Side, 0);
    Passed = EvaluateNear("GetACSDeadTimeEnd()", Side, "Coincident X and D crystals extend the shared window to 7 µs", M.GetACSDeadTimeEnd().GetAsDouble(), 300.000007, 2e-9) && Passed;
  }

  // The bottom ACS Z0 / Z1 has the crystals 0-4 (ACS_Z0_0 .. ACS_Z0_4 in COSISMEX.ACS.det): every crystal must veto
  vector<MString> Bottom = { "Z0", "Z1" };
  for (const MString& D : Bottom) {
    for (int Crystal = 0; Crystal <= 4; ++Crystal) {
      MSubModuleACSTrigger Z;
      Passed = EvaluateTrue("Initialize()", MString("valid file, ACS detector ") + D + " crystal " + Crystal, "Initialize succeeds", InitializeStandard(Z)) && Passed;
      Analyze(Z, 300.0, D, Crystal);
      Passed = EvaluateTrue("AnalyzeEvent()", MString("ACS detector ") + D + " crystal " + Crystal, "A hit creates a veto", Z.HasACSVeto()) && Passed;
    }
  }

  // Electronics sharing from the ACS channel distribution: Y0 shares Z0-4,
  // Y1 shares Z1-0, and the remaining Z0/Z1 crystals form separate groups.
  struct PanelPair {
    MString FirstDetector;
    int FirstCrystal;
    MString SecondDetector;
    int SecondCrystal;
    bool SharesDeadTime;
  };
  vector<PanelPair> Pairs = {
    { "Y0", 0, "Z0", 4, true },
    { "Y1", 2, "Z1", 0, true },
    { "Z0", 0, "Z0", 3, true },
    { "Z1", 1, "Z1", 4, true },
    { "Y0", 0, "Z0", 0, false },
    { "Y1", 2, "Z1", 1, false },
    { "Y1", 2, "Z1", 4, false },
    { "Z0", 0, "Z1", 1, false }
  };
  for (const PanelPair& Pair : Pairs) {
    MSubModuleACSTrigger M;
    MString Scenario = Pair.FirstDetector + " crystal " + Pair.FirstCrystal +
      " followed by " + Pair.SecondDetector + " crystal " + Pair.SecondCrystal;
    if (InitializeStandard(M) == false) {
      Passed = EvaluateTrue("Initialize()", Scenario, "Initialize succeeds", false) && Passed;
      continue;
    }
    Analyze(M, 300.0, Pair.FirstDetector, Pair.FirstCrystal);
    // 3 µs is after the 1 µs coincidence window, but inside the 5 µs dead time.
    Analyze(M, 300.000003, Pair.SecondDetector, Pair.SecondCrystal);
    Passed = Evaluate("IsACSDead()", Scenario, "Only a hit sharing the busy electronics is rejected", M.IsACSDead(), Pair.SharesDeadTime) && Passed;
    Passed = EvaluateNear("GetACSDeadTimeEnd()", Scenario, "An independent group starts its own dead time", M.GetACSDeadTimeEnd().GetAsDouble(), 300.0 + (Pair.SharesDeadTime ? 5e-6 : 8e-6), 2e-9) && Passed;
  }

  // A panel's dead time from an earlier window must not veto a later event after a short window on another panel
  MSubModuleACSTrigger P;
  Passed = EvaluateTrue("Initialize()", "valid file, two panels", "Initialize succeeds", InitializeStandard(P)) && Passed;
  Analyze(P, 100.0, "X0", 3);
  Analyze(P, 100.0000005, "X0", 4);
  double LongWindow = P.GetACSDeadTimeEnd().GetAsDouble() - 100.0;
  Analyze(P, 200.0, "X1", 1);
  double ShortWindow = P.GetACSDeadTimeEnd().GetAsDouble() - 200.0;
  Passed = EvaluateTrue("GetACSDeadTimeEnd()", "two crystals of X0 vs one crystal of X1", "Precondition: the two-crystal window is more than 1 us longer than the one-crystal window", LongWindow > ShortWindow + 1e-6) && Passed;
  if (LongWindow > ShortWindow + 1e-6) {
    // GeD-only event after the X1 window (and its 0.5 µs extension), but within the old X0 window length
    Analyze(P, 200.0 + LongWindow, "");
    Passed = EvaluateFalse("HasACSVeto()", "GeD-only event after the X1 window, within the length of an old X0 window", "No panel is busy, thus the event is not vetoed", P.HasACSVeto()) && Passed;
  }

  // An unknown detector is ignored
  MSubModuleACSTrigger U;
  Passed = EvaluateTrue("Initialize()", "valid file, unknown detector", "Initialize succeeds", InitializeStandard(U)) && Passed;
  Analyze(U, 300.0, "Q9", 1);
  Passed = EvaluateFalse("AnalyzeEvent()", "unknown ACS detector Q9", "No veto is created", U.HasACSVeto()) && Passed;

  return Passed;
}


////////////////////////////////////////////////////////////////////////////////


int main()
{
  UTNSubModuleACSTrigger Test;
  return Test.Run() == true ? 0 : 1;
}


// UTNSubModuleACSTrigger.cxx: the end...
////////////////////////////////////////////////////////////////////////////////
