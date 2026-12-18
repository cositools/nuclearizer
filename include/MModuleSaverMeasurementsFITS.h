/*
 * MModuleSaverMeasurementsFITS.h
 *
 * Copyright (C) by Andreas Zoglauer, WingYeung Ma.
 * All rights reserved.
 *
 * Please see the source-file for the copyright-notice.
 *
 */


#ifndef __MModuleSaverMeasurementsFITS__
#define __MModuleSaverMeasurementsFITS__


////////////////////////////////////////////////////////////////////////////////


// Standard libs:
#include <vector>
#include <valarray>
#include <string>
#include <cstdint>

// ROOT libs:

// MEGAlib libs:
#include "MGlobal.h"
#include "MString.h"
#include "MVector.h"

// Nuclearizer libs:
#include "MModule.h"
#include "MFITSWriterL1a.h"

// CCfits libs
#include <CCfits/CCfits>
using namespace CCfits;


////////////////////////////////////////////////////////////////////////////////


//! A module to save hit-level events to FITS data files
class MModuleSaverMeasurementsFITS : public MModule
{
  // public interface:
 public:
  //! Default constructor
  MModuleSaverMeasurementsFITS();
  //! Constructor with explicit XML tag and default output level
  MModuleSaverMeasurementsFITS(MString XmlTag, int OutputDataLevel, MString Name);
  //! Default destructor
  virtual ~MModuleSaverMeasurementsFITS();

  //! Create a new object of this class
  virtual MModuleSaverMeasurementsFITS* Clone() { return new MModuleSaverMeasurementsFITS(m_XmlTag, m_OutputDataLevel, m_Name); }

  //! Initialize the module
  virtual bool Initialize();

  //! Finalize the module
  virtual void Finalize();

  //! Main data analysis routine, which updates the event to a new level
  virtual bool AnalyzeEvent(MReadOutAssembly* Event);

  //! Show the options GUI
  virtual void ShowOptionsGUI();

  //! Read the configuration data from an XML node
  virtual bool ReadXmlConfiguration(MXmlNode* Node);
  //! Create an XML node tree from the configuration
  virtual MXmlNode* CreateXmlConfiguration();

  //! Set the output file name
  void SetFileName(const MString& FileName) { m_FileName = FileName; }
  //! Get the output file name
  MString GetFileName() const { return m_FileName; }

  //! Set the SAA file name (write GTI)
  void SetSAAFileName(const MString& SAAFileName) { m_SAAFileName = SAAFileName; }
  //! Get the SAA file name
  MString GetSAAFileName() const { return m_SAAFileName; }

  //! Set the attitude file name (write L2 Galactic columns)
  void SetAttitudeFileName(const MString& AttitudeFileName) { m_AttitudeFileName = AttitudeFileName; }
  //! Get the attitude file name
  MString GetAttitudeFileName() const { return m_AttitudeFileName; }

  // protected methods:
 protected:
  //! Create the FITS file and extensions
  bool CreateFITSFile(MString FileName);
  //! Read the SAA intervals from the SAA file
  bool ReadSAAFile();
  //! Write the GTI rows
  void WriteGTI();
  //! Read the spacecraft axes from the attitude file
  bool ReadAttitudeFile();
  //! Return the attitude row whose START to STOP contains the time, -1 if there is none
  int FindAttitudeRow(double Time) const;
  //! Flush current batch to FITS file
  bool FlushBatch();
  //! Configure predecessor requirements for the selected output level
  void ConfigurePreceedingModules();


  // private methods:
 private:


  // protected members:
 protected:


  // private members:
 private:
  //! Output file name
  MString m_FileName;

  //! SAA file name (a CSV file)
  MString m_SAAFileName;
  //! One SAA interval, in mission seconds
  struct SAAInterval {
    double start;
    double stop;
  };
  //! SAA intervals read from the SAA file, sorted by start
  std::vector<SAAInterval> m_SAAIntervals;

  //! Attitude file name
  MString m_AttitudeFileName;
  //! Attitude rows, sorted by START: START and STOP in mission seconds, spacecraft +X and +Z axes as Galactic unit vectors
  std::vector<double> m_AttitudeStart;
  std::vector<double> m_AttitudeStop;
  std::vector<MVector> m_AttitudeXAxis;
  std::vector<MVector> m_AttitudeZAxis;

  //! Output data level: 0 = L1a (raw hits), 1 = L1b (all events, with QUALITY_FLAG), 2 = L2 (screened, no QUALITY_FLAG)
  int m_OutputDataLevel;

  //! L1a writer, used only when m_OutputDataLevel == 0
  MFITSWriterL1a m_L1aWriter;

  //! The FITS file object pointer
  FITS* m_FITSFile;

  //! Primary HDU (HDU 0) - header/metadata
  PHDU* m_PrimaryHDU;

  //! Science data table extension
  ExtHDU* m_ScienceTable;

  //! GTI table extension (2nd extension)
  ExtHDU* m_GTITable;

  //! Total number of events written
  long m_TotalEventsWritten;

  //! Total number of events skipped (L2 screening)
  long m_TotalEventsSkipped;

  //! First event time seen, RTS (mission seconds since 2025-01-01)
  double m_FirstEventTime_RTS;

  //! Last event time seen, RTS (mission seconds since 2025-01-01)
  double m_LastEventTime_RTS;

  //! Whether any events have been processed yet
  bool m_HasEvents;

  //! Batch size for writing FITS data
  static const long m_BatchSize = 100;

  //! Current row where next batch will be written
  long m_BatchStartRow;

  //! Number of events in current batch
  long m_BatchEventCount;

  //! Batch data storage for scalar columns
  std::vector<double> m_BatchTIME;
  std::vector<uint32_t> m_BatchEVENTID;       // Document said 1J = signed 32-bit, but I think we should use unsigned because EVENTID should always be >= 1?
  std::vector<uint8_t> m_BatchEVENTTYPE;
  std::vector<uint8_t> m_BatchEVENTCLASS;
  std::vector<uint8_t> m_BatchNUMHIT;
  std::vector<uint8_t> m_BatchVETO;
  std::vector<std::string> m_BatchQUALITY_FLAG; //64A string

  //! Batch data storage for fixed-length array columns (event-level)
  std::vector<std::valarray<float>> m_BatchSTATTEST;     // 8E
  std::vector<std::valarray<float>> m_BatchRECOILDIR;    // 3E
  std::vector<std::valarray<float>> m_BatchRECOILDIR_ERR;// 3E

  //! Batch data storage for variable-length array columns (hit-level data)
  std::vector<std::valarray<uint8_t>> m_BatchSEQHIT; // L1b only, PB(50)
  std::vector<std::valarray<float>> m_BatchX;
  std::vector<std::valarray<float>> m_BatchY;
  std::vector<std::valarray<float>> m_BatchZ;
  std::vector<std::valarray<float>> m_BatchX_ERR;
  std::vector<std::valarray<float>> m_BatchY_ERR;
  std::vector<std::valarray<float>> m_BatchZ_ERR;
  std::vector<std::valarray<float>> m_BatchENERGY;
  std::vector<std::valarray<float>> m_BatchENERGY_ERR;

  //! Batch data storage for the L2-only columns
  std::vector<float> m_BatchTOTAL_ENERGY;
  std::vector<float> m_BatchPHI;
  std::vector<float> m_BatchPSI_GAL;
  std::vector<float> m_BatchCHI_GAL;
  std::vector<std::valarray<float>> m_BatchPSICHI_GAL_CART; // 3E
  std::vector<float> m_BatchPSI_SC;
  std::vector<float> m_BatchCHI_SC;
  std::vector<std::valarray<float>> m_BatchPSICHI_SC_CART; // 3E
  std::vector<float> m_BatchFIRST_DISTANCE;


#ifdef ___CLING___
 public:
  ClassDef(MModuleSaverMeasurementsFITS, 0) // no description
#endif

};

#endif


////////////////////////////////////////////////////////////////////////////////
