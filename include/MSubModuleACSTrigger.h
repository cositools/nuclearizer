/*
 * MSubModuleACSTrigger.h
 *
 * Copyright (C) by Andreas Zoglauer, Parshad Patel.
 * All rights reserved.
 *
 * Please see the source-file for the copyright-notice.
 *
 */


#ifndef __MSubModuleACSTrigger__
#define __MSubModuleACSTrigger__


////////////////////////////////////////////////////////////////////////////////


// Standard libs:
#include <vector>
#include <unordered_set>
using namespace std;

// ROOT libs:

// MEGAlib libs:
#include "MGlobal.h"
#include "MSubModule.h"
#include "MSimEvent.h"
#include "MSimHT.h"
#include "MDVolumeSequence.h"
#include "MDDetector.h"

// Nuclearizer libs:
#include "MDEECrystalHit.h"

// Forward declarations:


////////////////////////////////////////////////////////////////////////////////


class MSubModuleACSTrigger : public MSubModule
{
  // public interface:
 public:
  //! Default constructor
  MSubModuleACSTrigger();

  //! No copy constructor
  MSubModuleACSTrigger(const MSubModuleACSTrigger&) = delete;
  //! No copy assignment
  MSubModuleACSTrigger& operator=(const MSubModuleACSTrigger&) = delete;
  //! No move constructors
  MSubModuleACSTrigger(MSubModuleACSTrigger&&) = delete;
  //! No move operators
  MSubModuleACSTrigger& operator=(MSubModuleACSTrigger&&) = delete;

  //! Set deadtime parameters file name
  void SetDeadtimeFileName(const MString& FileName)
  {
    m_DeadtimeFileName = FileName;
  }
  //! Get deadtime parameters file name
  MString GetDeadtimeFileName() const
  {
    return m_DeadtimeFileName;
  }

  //! Default destructor
  virtual ~MSubModuleACSTrigger();

  //! Initialize the module
  virtual bool Initialize();

  //! Clear event data from the module
  virtual void Clear();

  //! Main data analysis routine
  virtual bool AnalyzeEvent(MReadOutAssembly* Event);

  //! Return true if we have an ACS veto - filled after AnalyzeEvent
  bool HasACSVeto() const { return m_HasACSVeto; }

  //! Return the time when the dead time ends - filled after AnalyzeEvent
  MTime GetACSDeadTimeEnd() const { return m_DeadTimeEnd; }
  //! Return the ACS hit time that caused the current veto
  MTime GetACSVetoTime() const { return MTime(m_ACSVetoTime); }

  //! Get total ACS deadtime for a panel
  double GetTotalACSDeadtime(int panel) const { 
    if (panel >= 0 && panel < nACSPanels) return m_TotalACSDeadtime[panel];
    return 0.0;
  }

  //! Get ACS hit counts
  int GetACSHitCounts() const { return m_NumACSHitCounts; }

  //! Get BGO hits erased
  int GetBGOHitsErased() const { return m_NumBGOHitsErased; }

  //! Check if ACS is currently dead
  bool IsACSDead() const { return m_IsACSDead; }

  //! Finalize the module
  virtual void Finalize();

  //! Read the configuration data from an XML node
  virtual bool ReadXmlConfiguration(MXmlNode* Node);
  //! Create an XML node tree from the configuration
  virtual MXmlNode* CreateXmlConfiguration(MXmlNode* Node);

  // protected methods:
 protected:
  //! Parse deadtime file
  bool ParseDeadtimeFile();

  //! Calculate ASIC deadtime for ACS
  double CalculateASICDeadtime(vector<int> CrystalIDs);

  //! Process ACS hits and update ACS deadtime state
  bool ProcessACSHits(MReadOutAssembly* Event);

  // private members:
 private:
  //! Deadtime parameters file name
  MString m_DeadtimeFileName;

  //! Current event time
  double m_EventTime;

  //! Flag indicating that an ACS veto has been raised
  bool m_HasACSVeto;
  //! Time when the ACS dead time ends
  MTime m_DeadTimeEnd;
  //! ACS hit time that caused the current veto
  double m_ACSVetoTime;

  //! ACS threshold in keV
  double m_ACSThreshold;
  //! ACS pulse duration in seconds
  double m_ACSPulseDuration;
  //! ACS delay 1 before trigger in seconds
  double m_ACSDelayBefore;
  //! ACS delay 2 before trigger in seconds
  double m_ACSDelayAfter;
  //! Adjustment to ACS veto window in seconds
  double m_ACSVetoWindowDelta;
  //! ACS deadtime per channel read out in seconds
  double m_ASICDeadTimePerChannel;
  
  //! Number of ACS hits before deadtime
  unsigned long m_NumACSHitCounts;
  //! Number of BGO hits erased due to deadtime
  unsigned long m_NumBGOHitsErased;
  //! Bool to store if corresponding ACS ASIC is dead or not
  bool m_IsACSDead;

  //! First event time in seconds
  double m_FirstTime;
  //! Last event time in seconds
  double m_LastTime;

  //! Number of ACS panels
  static const int nACSPanels = 6;
  
  //! Last hit time for each ACS panel
  vector<double> m_ACSLastHitTime;
  //! Current Deadtime for each ACS panel
  vector<double> m_ACSDeadtime;
  //! Total Deadtime (added up over time) for each ACS panel
  vector<double> m_TotalACSDeadtime;
  
  //! ACS crystal IDs for particular hits
  vector<vector<int>> m_ACSHitCrystalID;

  //! GeD detectors hit (for deadtime calculation)
  vector<int> m_DetectorsHitForACSVeto;
  
  //! Number of GeD detectors
  static const int nDets = 12;

#ifdef ___CLING___
 public:
  ClassDef(MSubModuleACSTrigger, 0) // no description
#endif

};

#endif


////////////////////////////////////////////////////////////////////////////////
