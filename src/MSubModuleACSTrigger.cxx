/*
 * MSubModuleACSTrigger.cxx
 *
 *
 * Copyright (C) by Andreas Zoglauer, Parshad Patel.
 * All rights reserved.
 *
 *
 * This code implementation is the intellectual property of
 * Andreas Zoglauer.
 *
 * By copying, distributing or modifying the Program (or any work
 * based on the Program) you indicate your acceptance of this statement,
 * and all its terms.
 *
 */


////////////////////////////////////////////////////////////////////////////////
//
// MSubModuleACSTrigger
//
////////////////////////////////////////////////////////////////////////////////


// Include the header:
#include "MSubModuleACSTrigger.h"

// Standard libs:
#include <algorithm>
#include <limits>

// ROOT libs:

// MEGAlib libs:
#include "MSubModule.h"
#include "MParser.h"


////////////////////////////////////////////////////////////////////////////////


#ifdef ___CLING___
ClassImp(MSubModuleACSTrigger)
#endif


////////////////////////////////////////////////////////////////////////////////


MSubModuleACSTrigger::MSubModuleACSTrigger() : MSubModule()
{
  // Construct an instance of MSubModuleACSTrigger

  m_Name = "DEE ACS trigger module";

  m_EventTime = 0.0;
  m_HasACSVeto = false;
  m_IsACSDead = false;
  m_ACSVetoTime = 0.0;
  m_ACSVetoWindowDelta = 0.0;
  m_DeadTimeEnd = MTime(0.0);

  // Initialize ACS parameters with default values
  m_ACSThreshold = -1.0; // Need to change this value at some point
  
  m_NumACSHitCounts = 0;
  m_NumBGOHitsErased = 0;

  m_FirstTime = std::numeric_limits<double>::max();
  m_LastTime = 0.0;

  // Initialize vectors
  m_ACSLastHitTime = vector<double>(nACSPanels, -10.0);
  m_ACSDeadtime = vector<double>(nACSPanels, 0.0);
  m_TotalACSDeadtime = vector<double>(nACSPanels, 0.0);
  m_ACSHitCrystalID = vector<vector<int>>(nACSPanels);
  m_DetectorsHitForACSVeto = vector<int>(nDets, 0);
}


////////////////////////////////////////////////////////////////////////////////


MSubModuleACSTrigger::~MSubModuleACSTrigger()
{
  // Delete this instance of MSubModuleACSTrigger
}


////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSTrigger::Initialize()
{
  // Initialize the module

  // Timing parameters must be supplied by a deadtime file.
  if (m_DeadtimeFileName.IsEmpty() == true) {
    if (g_Verbosity >= c_Error) cout << m_Name << ": A deadtime parameters file is required" << endl;
    return false;
  }
  if (ParseDeadtimeFile() == false) {
    if (g_Verbosity >= c_Error) cout<<"Error: Unable to read deadtime parameters file"<<endl;
    return false;
  }

  // A new run must not inherit a previous run's windows or statistics.
  m_ACSLastHitTime.assign(nACSPanels, -10.0);
  m_ACSDeadtime.assign(nACSPanels, 0.0);
  m_ACSHitCrystalID.assign(nACSPanels, vector<int>());
  m_TotalACSDeadtime.assign(nACSPanels, 0.0);
  m_NumACSHitCounts = 0;
  m_NumBGOHitsErased = 0;
  m_FirstTime = std::numeric_limits<double>::max();
  m_LastTime = 0.0;
  m_DeadTimeEnd = MTime(0.0);
  Clear();

  return MSubModule::Initialize();
}


////////////////////////////////////////////////////////////////////////////////


void MSubModuleACSTrigger::Clear()
{
  // Clear for the next event

  m_HasACSVeto = false;
  m_IsACSDead = false;
  m_ACSVetoTime = 0.0;
  // Keep panel windows and their accepted channels until they expire.
  
  m_DetectorsHitForACSVeto = vector<int>(nDets, 0);

  MSubModule::Clear();
}


////////////////////////////////////////////////////////////////////////////////


double MSubModuleACSTrigger::CalculateASICDeadtime(vector<int> CrystalIDs)
{
  // Calculate deadtime for ACS ASICs
  double deadtime = 0;
  int countUnique = 0;

  if (CrystalIDs.empty()) {
    return 0.0;
  }

  unordered_set<int> BGOCrystalsSet;
  for (int ID : CrystalIDs) {
    BGOCrystalsSet.insert(ID);
  }

  // Count the number of unique channels read out (2 for each hit in the BGO)
  countUnique = BGOCrystalsSet.size() * 2;
  deadtime = m_ACSDelayBefore + (m_ASICDeadTimePerChannel * countUnique) + m_ACSDelayAfter;
  
  if (deadtime < m_ACSPulseDuration) {
    deadtime = m_ACSPulseDuration;
  }

  return deadtime;
}

////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSTrigger::ProcessACSHits(MReadOutAssembly* Event)
{
  // Process ACS crystal hits and update ACS deadtime state

  // // Track which GeD detectors got hit (for later deadtime update)
  // list<MDEEStripHit>& LVHits = Event->GetDEEStripHitLVListReference();
  // for (const MDEEStripHit& Hit : LVHits) {
  //   int DetID = Hit.m_ROE.GetDetectorID();
  //   if (DetID >= 0 && DetID < nDets) {
  //     m_DetectorsHitForACSVeto[DetID] = 1;
  //   }
  // }

  // Process ACS crystal hits
  list<MDEECrystalHit>& CrystalHits = Event->GetDEECrystalHitListReference();
  
  for (auto Hit = CrystalHits.begin(); Hit != CrystalHits.end(); ) {
    MDEECrystalHit& CHit = *Hit;
    m_NumACSHitCounts += 1;
    
    MString DetectorID = CHit.m_DetectorID;
    int CrystalID = CHit.m_CrystalID;
    double energy = CHit.m_Energy;

    if (energy > m_ACSThreshold) {
      // Find which panel group this detector belongs to
      int ACSDetGroup = -1;
      int ReadoutCrystalID = CrystalID;

      if (DetectorID == "X0" || (DetectorID == "D0" && CrystalID == 0)) {
        ACSDetGroup = 0;
        // D0-0 is the fourth crystal on the X0 electronics.
        if (DetectorID == "D0") ReadoutCrystalID = 3;
      }
      else if (DetectorID == "X1" || (DetectorID == "D1" && CrystalID == 0)) {
        ACSDetGroup = 1;
        // D1-0 is the fourth crystal on the X1 electronics.
        if (DetectorID == "D1") ReadoutCrystalID = 3;
      }
      else if (DetectorID == "Y0" || (DetectorID == "Z0" && CrystalID == 4)) {
        ACSDetGroup = 2;
        if (DetectorID == "Z0") ReadoutCrystalID = 3;
      }
      else if (DetectorID == "Y1" || (DetectorID == "Z1" && CrystalID == 0)) {
        ACSDetGroup = 3;
        // Y1-0 and Z1-0 are distinct crystals on this group's electronics.
        if (DetectorID == "Z1") ReadoutCrystalID = 3;
      }
      else if (DetectorID == "Z0" && CrystalID >= 0 && CrystalID <= 3) {
        ACSDetGroup = 4;
      }
      else if (DetectorID == "Z1" && CrystalID >= 1 && CrystalID <= 4) {
        ACSDetGroup = 5;
        ReadoutCrystalID = CrystalID - 1;
      }
      else {
        if (g_Verbosity >= c_Warning) {
          cout << m_Name << ": Warning - ACS detector " << DetectorID 
                << " not found in any panel group" << endl;
        }
        ++Hit;
        continue;
      }

      // Check deadtime conditions
      if (m_ACSHitCrystalID[ACSDetGroup].empty() == true ||
          m_EventTime > (m_ACSLastHitTime[ACSDetGroup] + m_ACSDeadtime[ACSDetGroup])) {
        // Event occurred after deadtime - start new veto window
        m_ACSHitCrystalID[ACSDetGroup].clear();
        m_ACSLastHitTime[ACSDetGroup] = m_EventTime;
        m_ACSHitCrystalID[ACSDetGroup].push_back(ReadoutCrystalID);
        m_TotalACSDeadtime[ACSDetGroup] += m_ACSDeadtime[ACSDetGroup];
      }
      else if (m_EventTime <= (m_ACSLastHitTime[ACSDetGroup] + m_ACSDelayBefore)) {
        // Event occurred within coincidence window - add to existing veto
        m_ACSHitCrystalID[ACSDetGroup].push_back(ReadoutCrystalID);
      }
      else {
        // Event occurred within deadtime
        m_IsACSDead = true;
        m_NumBGOHitsErased += 1;
        Hit = CrystalHits.erase(Hit);
        continue;
      }

      // Update immediately: subsequent hits can extend this same window.
      m_ACSDeadtime[ACSDetGroup] = CalculateASICDeadtime(m_ACSHitCrystalID[ACSDetGroup]);
    }
    ++Hit;
  }

  return true;
}


////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSTrigger::ParseDeadtimeFile()
{
  // Read in deadtime parameters file
  // Format:
  //   Row 1: strip trigger header
  //   Row 2: strip trigger parameters
  //   Row 3: ACS trigger header
  //   Row 4: ACS trigger parameters

  MParser Parser;
  if (Parser.Open(m_DeadtimeFileName) == false) {
    if (g_Verbosity >= c_Error) cout << m_Name << ": Unable to open deadtime parameters file: " << m_DeadtimeFileName << endl;
    return false;
  }

  if (Parser.GetNLines() < 4) {
    if (g_Verbosity >= c_Error) cout << m_Name << ": Deadtime file does not have enough data" << endl;
    return false;
  }

  MTokenizer* ACSTokenizer = Parser.GetTokenizerAt(3);
  if (ACSTokenizer->GetNTokens() != 5) {
    if (g_Verbosity >= c_Error) cout << m_Name << ": ACS deadtime row must contain exactly 5 values" << endl;
    return false;
  }

  for (unsigned int i = 0; i < 5; ++i) {
    if (ACSTokenizer->GetTokenAtAsString(i).IsNumber() == false) {
      if (g_Verbosity >= c_Error) cout << m_Name << ": ACS deadtime value " << i + 1 << " must be a valid number" << endl;
      return false;
    }
  }

  m_ASICDeadTimePerChannel = ACSTokenizer->GetTokenAtAsDouble(0);
  m_ACSPulseDuration = ACSTokenizer->GetTokenAtAsDouble(1);
  m_ACSDelayBefore = ACSTokenizer->GetTokenAtAsDouble(2);
  m_ACSDelayAfter = ACSTokenizer->GetTokenAtAsDouble(3);
  m_ACSVetoWindowDelta = ACSTokenizer->GetTokenAtAsDouble(4);

  return true;
}


////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSTrigger::AnalyzeEvent(MReadOutAssembly* Event)
{
  // Main data analysis routine for ACS trigger and veto

  m_HasACSVeto = false;
  m_IsACSDead = false;
  m_ACSVetoTime = 0.0;

  m_EventTime = Event->GetTimeUTC().GetAsSeconds();

  // Retain a panel's channels through its complete readout and veto window.
  // Once expired, account for its dead time exactly once and discard its state.
  for (int group = 0; group < nACSPanels; ++group) {
    if (m_ACSHitCrystalID[group].empty() == false &&
        m_EventTime > m_ACSLastHitTime[group] + m_ACSDeadtime[group] +
          std::max(0.0, m_ACSVetoWindowDelta)) {
      m_TotalACSDeadtime[group] += m_ACSDeadtime[group];
      m_ACSHitCrystalID[group].clear();
      m_ACSDeadtime[group] = 0.0;
      m_ACSLastHitTime[group] = -10.0;
    }
  }

  ProcessACSHits(Event);

  // The global veto lasts until the latest active panel window ends. Keep each
  // duration paired with its own start, including any coincident-hit extension.
  double maxDeadTimeEnd = 0.0;
  double maxVetoEnd = -std::numeric_limits<double>::infinity();
  for (int group = 0; group < nACSPanels; ++group) {
    if (m_ACSHitCrystalID[group].empty() == true) continue;

    double DeadTimeEnd = m_ACSLastHitTime[group] + m_ACSDeadtime[group];
    maxDeadTimeEnd = std::max(maxDeadTimeEnd, DeadTimeEnd);
    double VetoEnd = DeadTimeEnd + m_ACSVetoWindowDelta;
    if (m_EventTime >= m_ACSLastHitTime[group] && m_EventTime <= VetoEnd &&
        VetoEnd > maxVetoEnd) {
      maxVetoEnd = VetoEnd;
      m_ACSVetoTime = m_ACSLastHitTime[group];
      m_HasACSVeto = true;
    }
  }
  m_DeadTimeEnd = MTime(maxDeadTimeEnd);

  if (m_EventTime < m_FirstTime) {
    m_FirstTime = m_EventTime;
  }
  if (m_EventTime > m_LastTime) {
    m_LastTime = m_EventTime;
  }

  return true;
}


////////////////////////////////////////////////////////////////////////////////


void MSubModuleACSTrigger::Finalize()
{
  // Finalize the analysis - do all cleanup

  // Print ACS trigger module diagnostics
  if (g_Verbosity >= c_Info) {
    cout << "###################" << endl
        << "ACS TRIGGER MODULE STATISTICS" << endl
        << "###################" << endl;
    
    double simTime = m_LastTime - m_FirstTime;
    if (simTime > 0) {
      cout << "Simulation time: " << simTime << " seconds" << endl;
    }
    
    cout << "Total BGO hits before BGO deadtime: " << m_NumACSHitCounts << endl;
    
    for (int i = 0; i < nACSPanels; i++) {
      cout << "ACS Panel " << i << " dead time: " << m_TotalACSDeadtime[i] << " seconds" << endl;
      if (simTime > 0) {
        double liveFraction = 1.0 - (m_TotalACSDeadtime[i] / simTime);
        cout << "  Livetime fraction: " << liveFraction << endl;
      }
    }
    
    cout << "BGO hits erased due to BGO being dead: " << m_NumBGOHitsErased << endl;
    
    if (simTime > 0) {
      double rateAfterDT = (m_NumACSHitCounts - m_NumBGOHitsErased) / simTime;
      cout << "ACS rate after deadtime: " << rateAfterDT << " cps" << endl;
    }
  }

  MSubModule::Finalize();
}


////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSTrigger::ReadXmlConfiguration(MXmlNode* Node)
{
  //! Read the configuration data from an XML node

  return true;
}


////////////////////////////////////////////////////////////////////////////////


MXmlNode* MSubModuleACSTrigger::CreateXmlConfiguration(MXmlNode* Node)
{
  //! Create an XML node tree from the configuration
  
  return Node;
}


// MSubModuleACSTrigger.cxx: the end...
////////////////////////////////////////////////////////////////////////////////
