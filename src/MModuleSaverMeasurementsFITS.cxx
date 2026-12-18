/*
 * MModuleSaverMeasurementsFITS.cxx
 *
 *
 * Copyright (C) by Andreas Zoglauer, WingYeung Ma.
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
// MModuleSaverMeasurementsFITS
//
////////////////////////////////////////////////////////////////////////////////


// Include the header:
#include "MModuleSaverMeasurementsFITS.h"

// Standard libs:
#include <algorithm>
#include <ctime>
#include <fstream>
#include <limits>
#include <sstream>
using namespace std;

// ROOT libs:
#include "TGClient.h"

// MEGAlib libs:
#include "MGUIOptionsSaverMeasurementsFITS.h"
#include "MHit.h"
#include "MPhysicalEvent.h"
#include "MPhysicalEventHit.h"
#include "MComptonEvent.h"
#include "MPhotoEvent.h"


////////////////////////////////////////////////////////////////////////////////


#ifdef ___CLING___
ClassImp(MModuleSaverMeasurementsFITS)
#endif


////////////////////////////////////////////////////////////////////////////////


MModuleSaverMeasurementsFITS::MModuleSaverMeasurementsFITS() :
  MModuleSaverMeasurementsFITS("XmlTagSaverMeasurementsFITS", 1, "Save events to FITS files (L1b/L2)")
{
}


////////////////////////////////////////////////////////////////////////////////


MModuleSaverMeasurementsFITS::MModuleSaverMeasurementsFITS(MString XmlTag, int OutputDataLevel, MString Name) : MModule()
{
  // Construct an instance of MModuleSaverMeasurementsFITS

  // Set all module relevant information

  // Set the module name --- has to be unique
  m_Name = Name;

  // Set the XML tag --- has to be unique --- no spaces allowed
  m_XmlTag = XmlTag;

  // Set all types this modules handles
  AddModuleType(MAssembly::c_EventSaver);

  AddSucceedingModuleType(MAssembly::c_NoRestriction);

  // Allow multiple savers per sequence
  SetTypeExclusive(false);

  // Set if this module has an options GUI
  m_HasOptionsGUI = true;

  // Allow the use of multiple threads and instances
  m_AllowMultiThreading = true;
  m_AllowMultipleInstances = false;

  m_FITSFile = nullptr;
  m_PrimaryHDU = nullptr;
  m_ScienceTable = nullptr;
  m_GTITable = nullptr;
  m_TotalEventsWritten = 0;
  m_TotalEventsSkipped = 0;
  m_BatchStartRow = 1;
  m_BatchEventCount = 0;
  m_OutputDataLevel = OutputDataLevel; // 0 = L1a, 1 = L1b, 2 = L2
  m_FirstEventTime_RTS = 0.0;
  m_LastEventTime_RTS = 0.0;
  m_HasEvents = false;

  ConfigurePreceedingModules();
}


////////////////////////////////////////////////////////////////////////////////


MModuleSaverMeasurementsFITS::~MModuleSaverMeasurementsFITS()
{
  // Delete this instance of MModuleSaverMeasurementsFITS
}


////////////////////////////////////////////////////////////////////////////////


// J2000 to Galactic rotation matrix
static const double J2000ToGalactic[3][3] = {
  {-0.0548755393957145, -0.8734371047274332, -0.4838349917703224},
  { 0.4941094536233634, -0.4448295942988162,  0.7469822487020499},
  {-0.8676661356858694, -0.1980763896109499,  0.4559837945175692}
};


////////////////////////////////////////////////////////////////////////////////


static MVector J2000ToGalacticUnitVector(double RA, double Dec)
{
  // RA and Dec [deg] in J2000 to a Galactic unit vector
  MVector j2000(cos(Dec*c_Rad)*cos(RA*c_Rad), cos(Dec*c_Rad)*sin(RA*c_Rad), sin(Dec*c_Rad));
  double galactic[3];
  for (int i = 0; i < 3; ++i) {
    galactic[i] = J2000ToGalactic[i][0]*j2000.X() + J2000ToGalactic[i][1]*j2000.Y() + J2000ToGalactic[i][2]*j2000.Z();
  }
  return MVector(galactic[0], galactic[1], galactic[2]);
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsFITS::Initialize()
{
  // Initialize the module

  if (m_FileName == "") {
    if (g_Verbosity >= c_Error) cout<<m_XmlTag<<": No output file name specified."<<endl;
    return false;
  }

  // If output data level is 0, call the external m_L1aWriter
  if (m_OutputDataLevel == 0) {
    if (m_L1aWriter.Create(m_FileName) == false) {
      if (g_Verbosity >= c_Error) cout<<m_XmlTag<<": Unable to create L1a FITS file."<<endl;
      return false;
    }
    return MModule::Initialize();
  }

  // Read SAA intervals to write GTI
  if (m_SAAFileName != "") {
    if (ReadSAAFile() == false) {
      if (g_Verbosity >= c_Error) cout<<m_XmlTag<<": Unable to read the SAA file: "<<m_SAAFileName<<endl;
      return false;
    }
  }

  // Read the attiude file
  if (m_OutputDataLevel == 2 && m_AttitudeFileName != "") {
    if (ReadAttitudeFile() == false) {
      if (g_Verbosity >= c_Error) cout<<m_XmlTag<<": Unable to read the attitude file: "<<m_AttitudeFileName<<endl;
      return false;
    }
  }

  // Create the FITS file
  if (CreateFITSFile(m_FileName) == false) {
    if (g_Verbosity >= c_Error) cout<<m_XmlTag<<": Unable to create FITS file."<<endl;
    return false;
  }

  return MModule::Initialize();
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsFITS::ReadSAAFile()
{
  // Read the SAA intervals from the SAA file

  m_SAAIntervals.clear();

  ifstream SAAFile(m_SAAFileName.Data());
  if (SAAFile.is_open() == false) {
    return false;
  }

  // Skip the header line
  string line;
  getline(SAAFile, line);

  while (getline(SAAFile, line)) {
    // Skip empty lines
    if (line.find_first_not_of(" \t\r") == string::npos) continue;

    double start = 0;
    double stop = 0;
    char comma = ' ';
    istringstream lineStream(line);
    lineStream >> start >> comma >> stop;
    if (lineStream.fail() == true || comma != ',' || stop < start) {
      if (g_Verbosity >= c_Error) cout<<m_XmlTag<<": Bad line in the SAA file: "<<line<<endl;
      return false;
    }
    m_SAAIntervals.push_back({start, stop});
  }

  // Sort the SAA intervals by start time
  sort(m_SAAIntervals.begin(), m_SAAIntervals.end(), [](const SAAInterval& a, const SAAInterval& b) { return a.start < b.start; });

  return true;
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsFITS::WriteGTI()
{
  // Write the GTI rows

  std::vector<double> gtiStarts;
  std::vector<double> gtiStops;

  double start = m_FirstEventTime_RTS;

  for (const auto& saa : m_SAAIntervals) {

    if (saa.stop <= start || saa.start >= m_LastEventTime_RTS) continue;

    // The good time ends where the SAA starts
    if (saa.start > start) {
      gtiStarts.push_back(start);
      gtiStops.push_back(saa.start);
    }

    // The next good time starts where the SAA ends
    start = saa.stop;
  }

  // The last good time ends at the last event
  if (start < m_LastEventTime_RTS) {
    gtiStarts.push_back(start);
    gtiStops.push_back(m_LastEventTime_RTS);
  }

  if (gtiStarts.empty() == false) {
    m_GTITable->column("START").write(gtiStarts, 1);
    m_GTITable->column("STOP").write(gtiStops, 1);
  }
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsFITS::ReadAttitudeFile()
{
  // Read START, STOP and the spacecraft +X and +Z axes (RA and DEC in deg, J2000)

  m_AttitudeStart.clear();
  m_AttitudeStop.clear();
  m_AttitudeXAxis.clear();
  m_AttitudeZAxis.clear();

  try {
    FITS attitudeFile(string(m_AttitudeFileName), RWmode::Read, string("SC_DATA"), true);
    ExtHDU& table = attitudeFile.extension("SC_DATA");
    long rows = table.rows();
    if (rows == 0) return true;

    std::vector<double> raX;
    std::vector<double> decX;
    std::vector<double> raZ;
    std::vector<double> decZ;
    table.column("START").read(m_AttitudeStart, 1, rows);
    table.column("STOP").read(m_AttitudeStop, 1, rows);
    table.column("RA_SCX").read(raX, 1, rows);
    table.column("DEC_SCX").read(decX, 1, rows);
    table.column("RA_SCZ").read(raZ, 1, rows);
    table.column("DEC_SCZ").read(decZ, 1, rows);

    for (long r = 0; r < rows; ++r) {
      m_AttitudeXAxis.push_back(J2000ToGalacticUnitVector(raX[r], decX[r]));
      m_AttitudeZAxis.push_back(J2000ToGalacticUnitVector(raZ[r], decZ[r]));
    }
  } catch (const CCfits::FitsException& e) {
    if (g_Verbosity >= c_Error) cout<<m_XmlTag<<": Error reading the attitude file: "<<e.message()<<endl;
    return false;
  }

  return true;
}


////////////////////////////////////////////////////////////////////////////////


int MModuleSaverMeasurementsFITS::FindAttitudeRow(double Time) const
{
  // Find the attitude row with START <= Time < STOP, or return -1 if no row covers the time

  // upper_bound gives the first row that starts after the time
  auto firstRowAfter = upper_bound(m_AttitudeStart.begin(), m_AttitudeStart.end(), Time);
  int firstRowAfterIndex = (int)(firstRowAfter - m_AttitudeStart.begin());

  int row = firstRowAfterIndex - 1;

  if (row < 0) return -1;
  if (Time >= m_AttitudeStop[row]) return -1;

  return row;
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsFITS::ConfigurePreceedingModules()
{
  // Start from a clean list
  ClearPreceedingModuleTypes();

  // The L1a saver should only be shown right after the measurement loader
  if (m_OutputDataLevel == 0) {
    AddPreceedingModuleType(MAssembly::c_EventLoaderMeasurement, true, true);
  } else if (m_OutputDataLevel == 1 || m_OutputDataLevel == 2) {
    // For L1b and L2, the saver requires event loader, strip pairing, depth calibration, and event reconstruction
    AddPreceedingModuleType(MAssembly::c_EventLoader);
    AddPreceedingModuleType(MAssembly::c_StripPairing);
    AddPreceedingModuleType(MAssembly::c_DepthCorrection);
    AddPreceedingModuleType(MAssembly::c_EventReconstruction);
  }
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsFITS::CreateFITSFile(MString FileName)
{
  // Create the FITS file using CCfits
  try {

    string levelStr = (m_OutputDataLevel == 2) ? "L2" : "L1b";
    if (g_Verbosity >= c_Info) cout<<m_XmlTag<<": Creating "<<levelStr<<" FITS file: "<<string(FileName)<<endl;

    // Create new FITS file (overwrite if exists)
    m_FITSFile = new FITS(string(FileName), RWmode::Write);

    // Get pointer to Primary HDU
    m_PrimaryHDU = &m_FITSFile->pHDU();

    // Add some keywords to primary HDU
    m_PrimaryHDU->addKey("TELESCOP", "COSI", "Mission name");
    m_PrimaryHDU->addKey("INSTRUME", "GCT", "Instrument name");
    m_PrimaryHDU->addKey("OBS_ID", "YYYYMMDD", "Observation ID"); //OBS_ID should have the same YYYYMMDD as the filename
    m_PrimaryHDU->addKey("DATE-OBS", "yyyy-mm-ddThh:mm:ss", "Start Date");  //DATE-OBS should have the start date and time of the data, and this should match the YYYYMMDD in the filename
    m_PrimaryHDU->addKey("DATE-END", "yyyy-mm-ddThh:mm:ss", "Stop Date");   //DATE-END should have the stop time of the data, i.e. the last timestamp
    m_PrimaryHDU->addKey("ORIGIN", "SSL", "Organization");

    // Get current time for DATE keyword
    time_t now = time(nullptr);
    struct tm* utc = gmtime(&now);
    char dateBuffer[32];
    strftime(dateBuffer, sizeof(dateBuffer), "%Y-%m-%dT%H:%M:%S", utc);
    m_PrimaryHDU->addKey("DATE", string(dateBuffer), "File creation date (UTC)"); //DATE should have the date of the file creation

    m_PrimaryHDU->addKey("CREATOR", "Nuclearizer", "Software that create 1st the file");

    bool isL1b = (m_OutputDataLevel == 1);
    string hitFormat    = isL1b ? "PE(50)" : "10E";

    // level: "both" = L1b and L2, "L1b" = L1b only, "L2" = L2 only
    struct ColSpec { string name, format, unit, comment, level; };

    // EVENTCLASS in L2 is now a header keyword, not a column
    const std::vector<ColSpec> columns = {
      {"TIME",            "1D",       "s",   "Mission Time in sec since 01 Jan 2025 00:00:00",                         "both"},
      {"EVENTID",         "1J",       "",    "Event ID, unique number that starts at 1 each day",                      "both"},
      {"EVENTTYPE",       "1B",       "",    "Type of event",                                                          "L1b"},
      {"EVENTCLASS",      "1B",       "",    "0=Compton, 1=photoabsor, 2=charge particle, 4=pair, 5=unknown",          "L1b"},
      {"NUMHIT",          "1B",       "",    "Number of Hits",                                                         "both"},
      {"STATTEST",        "8E",       "",    "Statistical Test",                                                       "L1b"},
      {"VETO",            "1B",       "",    "Veto flag: 0=none, 1=hard ACD veto, 2=soft ACD veto, 3=guard ring veto", "L1b"},
      {"SEQHIT",          "PB(50)",   "",    "Sequence of the Hits",                                                   "L1b"},
      {"X",               hitFormat,  "cm",  "X Location of the HITS",                                                 "both"},
      {"Y",               hitFormat,  "cm",  "Y Location of the HITS",                                                 "both"},
      {"Z",               hitFormat,  "cm",  "Z Location of the HITS",                                                 "both"},
      {"X_ERR",           hitFormat,  "cm",  "Error of X Location of the HITS",                                        "both"},
      {"Y_ERR",           hitFormat,  "cm",  "Error on Y Location of the HITS",                                        "both"},
      {"Z_ERR",           hitFormat,  "cm",  "Error on Z Location of the HITS",                                        "both"},
      {"ENERGY",          hitFormat,  "keV", "ENERGY of the HITS",                                                     "both"},
      {"ENERGY_ERR",      hitFormat,  "keV", "Error on ENERGY of the HITS",                                            "both"},
      {"RECOILDIR",       "3E",       "",    "Recoil electron direction",                                              "both"},
      {"RECOILDIR_ERR",   "3E",       "",    "Recoil electron direction error",                                        "both"},
      {"QUALITY_FLAG",    "64A",      "",    "String to specify quality of event calibration and reconstruction",      "L1b"},
      // L2-only columns
      {"TOTAL_ENERGY",    "1E",       "keV", "Event energy",                                                           "L2"},
      {"PHI",             "1E",       "rad", "Compton scatter angle",                                                  "L2"},
      {"PSI_GAL",         "1E",       "rad", "Psi in Galactic coords in Spherical Coordinates",                        "L2"},
      {"CHI_GAL",         "1E",       "rad", "Chi in Galactic coords in Spherical Coordinates",                        "L2"},
      {"PSICHI_GAL_CART", "3E",       "",    "Psi-Chi in Galactic coords in Cartesian Coordinates - unit vectors",     "L2"},
      {"PSI_SC",          "1E",       "rad", "Psi in Spacecraft coords in Spherical Coordinates",                      "L2"},
      {"CHI_SC",          "1E",       "rad", "Chi in Spacecraft coords in Spherical Coordinates",                      "L2"},
      {"PSICHI_SC_CART",  "3E",       "",    "Psi-Chi in Spacecraft coords in Cartesian Coordinates - unit vectors",   "L2"},
      {"FIRST_DISTANCE",  "1E",       "cm",  "Distance between first two hits",                                        "L2"},
    };

    std::vector<string> colNames, colFormats, colUnits;
    std::vector<string> colComments;
    colNames.reserve(columns.size());
    colFormats.reserve(columns.size());
    colUnits.reserve(columns.size());
    colComments.reserve(columns.size());

    for (const auto& col : columns) {
      // If we are in L2 and the column is L1b only, skip it; if we are in L1b and the column is L2 only, skip it
      if (col.level == "L1b" && !isL1b) continue;
      if (col.level == "L2" && isL1b) continue;
      colNames.push_back(col.name);
      colFormats.push_back(col.format);
      colUnits.push_back(col.unit);
      colComments.push_back(col.comment);
    }

    // Create binary table extension
    string extName = (m_OutputDataLevel == 2) ? "GCT_L2" : "GCT_L1B";
    m_ScienceTable = m_FITSFile->addTable(extName, 0, colNames, colFormats, colUnits);

    {
      m_ScienceTable->makeThisCurrent();
      int status = 0;
      for (size_t i = 0; i < colComments.size(); ++i) {
        char keyName[16];
        snprintf(keyName, sizeof(keyName), "TTYPE%zu", i + 1);
        fits_modify_comment(m_FITSFile->fitsPointer(),
                            keyName,
                            const_cast<char*>(colComments[i].c_str()),
                            &status);
      }
      if (status != 0 && g_Verbosity >= c_Warning) {
        cout << m_XmlTag << ": fits_modify_comment status=" << status << endl;
      }
    }

    // Add keywords to science table
    m_ScienceTable->addKey("EXTNAME", extName, "name of this HDU");
    m_ScienceTable->addKey("TELESCOP", "COSI", "Telescope mission name");
    m_ScienceTable->addKey("INSTRUME", "GCT", "Instrument name");
    m_ScienceTable->addKey("DATAMODE", "SYNC", "Instrument datamode: SYNC or ASYNC");
    m_ScienceTable->addKey("OBSMODE", "SCANNING", "Spacecraft observing mode");
    // L2 has only Compton events so write its EVENTCLASS 0, EVENTCLASS is now a header keyword, not a column
    if (m_OutputDataLevel == 2) {
      m_ScienceTable->addKey("EVENTCLASS", 0, "Event classification code number");
    }
    m_ScienceTable->addKey("OBSERVER", "John Tomsick", "Principal Investigator");
    m_ScienceTable->addKey("OBS_ID", "YYYYMMDD", "Observation ID"); //should match the YYYYMMDD of the filename
    m_ScienceTable->addKey("OBJECT", "ALLSKY", "Object/Target name or ALLSKY");
    m_ScienceTable->addKey("MJDREFI", 60676, "MJD reference day 01 Jan 2025 00:00:00");
    m_ScienceTable->addKey("MJDREFF", 8.007407407407E-04, "MJD reference (fraction of day)");
    m_ScienceTable->addKey("TIMEREF", "LOCAL", "Reference Frame");
    m_ScienceTable->addKey("TASSIGN", "SATELLITE", "Time assigned");
    m_ScienceTable->addKey("TIMESYS", "TT", "Time System");
    m_ScienceTable->addKey("TIMEUNIT", "s", "Time unit for timing header keywords");
    m_ScienceTable->addKey("CLOCKAPP", "F", "If clock corrections are applied (T/F)");
    m_ScienceTable->addKey("DATE-OBS", "yyyy-mm-ddThh:mm:ss", "Start Date"); //placeholder, this will be written after we read through all the events
    m_ScienceTable->addKey("DATE-END", "yyyy-mm-ddThh:mm:ss", "Stop Date"); // 
    m_ScienceTable->addKey("TSTART", 0.0, "[s] Observation start"); //placeholder, this will be written after we read through all the events
    m_ScienceTable->addKey("TSTOP", 0.0, "[s] Observation stop"); //
    m_ScienceTable->addKey("HDUCLASS", "OGIP", "format conforms to OGIP standard");
    m_ScienceTable->addKey("HDUCLAS1", "ARRAY", "hduclass1");
    m_ScienceTable->addKey("HDUCLAS2", "TOTAL", "hduclas2");
    m_ScienceTable->addKey("CREATOR", "Nuclearizer", "Software that create 1st the file");
    m_ScienceTable->addKey("PROCVER", "00.00.00.00", "Processing version");  // MM.XX.YY.NN; ICD reserves MM=00 for development/testing
    m_ScienceTable->addKey("CALDBVER", "cs20270101", "CALDB index version used");  // provisional value per ICD until first CALDB ingestion
    m_ScienceTable->addKey("SEQPNUM", 0, "Times the dataset has been processed");
    m_ScienceTable->addKey("ORIGIN", "SSL", "Origin of the FITS files");
    m_ScienceTable->addKey("DATE", string(dateBuffer), "File creation date (UTC)"); //DATE should have the date of the file creation (same as primary header)
    // CHECKSUM and DATASUM are written at file close in Finalize()

    // GTI extension for both L1b and L2
    std::vector<string> gtiNames = {"START", "STOP"};
    std::vector<string> gtiFormats = {"1D", "1D"};
    std::vector<string> gtiUnits = {"s", "s"};

    m_GTITable = m_FITSFile->addTable("GTI", 0, gtiNames, gtiFormats, gtiUnits);

    m_GTITable->addKey("EXTNAME", "GTI", "Binary table extension name");
    m_GTITable->addKey("HDUCLASS", "OGIP", "Format conforms to OGIP/GSFC standards");
    m_GTITable->addKey("HDUCLAS1", "GTI", "First class level");
    m_GTITable->addKey("HDUCLAS2", "STANDARD", "Second class level");
    m_GTITable->addKey("TELESCOP", "COSI", "Telescope (mission) name");
    m_GTITable->addKey("INSTRUME", "GCT", "Instrument name");
    m_GTITable->addKey("DATAMODE", "SYNC", "Instrument datamode: SYNC or ASYNC");
    m_GTITable->addKey("OBSMODE", "SCANNING", "Spacecraft observing mode");
    m_GTITable->addKey("OBSERVER", "John Tomsick", "Principal Investigator");
    m_GTITable->addKey("OBS_ID", "YYYYMMDD", "Observation ID"); //placeholder, this will be written in Finalize()
    m_GTITable->addKey("OBJECT", "ALLSKY", "Object/Target name or ALLSKY");
    m_GTITable->addKey("TIMESYS", "TT", "Reference Time System");
    m_GTITable->addKey("MJDREFI", 60676, "MJD reference day 1 Jan 2025 00:00:00");
    m_GTITable->addKey("MJDREFF", 8.007407407407E-04, "MJD reference (fraction of day)");
    m_GTITable->addKey("TIMEREF", "LOCAL", "Reference Frame");
    m_GTITable->addKey("TASSIGN", "SATELLITE", "Time assigned by clock");
    m_GTITable->addKey("TIMEUNIT", "s", "Time unit for timing header keyword");
    m_GTITable->addKey("TSTART", 0.0, "[s] Observation start"); //placeholder, this will be written in Finalize()
    m_GTITable->addKey("TSTOP", 0.0, "[s] Observation stop"); //
    m_GTITable->addKey("DATE-OBS", "yyyy-mm-ddThh:mm:ss", "Start date of observations"); //placeholder, this will be written in Finalize()
    m_GTITable->addKey("DATE-END", "yyyy-mm-ddThh:mm:ss", "End date of observations");
    m_GTITable->addKey("CLOCKAPP", false, "Clock correction applied ? (F/T)");
    m_GTITable->addKey("ORIGIN", "SSL", "Origin of fits file");
    m_GTITable->addKey("PROCVER", "00.00.00.00", "Processing script version number");
    if (m_OutputDataLevel == 2) {
      m_GTITable->addKey("SOFTVER", "0.0.0", "cosipy software version");
    }
    m_GTITable->addKey("CALDBVER", "cs20270101", "CALDB index version used");
    m_GTITable->addKey("CREATOR", "Nuclearizer", "Software creator of the file");
    m_GTITable->addKey("DATE", string(dateBuffer), "File creation date");
    // CHECKSUM and DATASUM are written at file close in Finalize()

    if (g_Verbosity >= c_Info) cout<<m_XmlTag<<": FITS file created successfully"<<endl;

    return true;

  } catch (const CCfits::FitsException& e) {
    if (g_Verbosity >= c_Error) cout<<m_XmlTag<<": Error creating FITS file: "<<e.message()<<endl;
    return false;
  }
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsFITS::AnalyzeEvent(MReadOutAssembly* Event)
{
  // Add this event to the batch, write batch when full

  // L1a mode: call the external L1a writer
  if (m_OutputDataLevel == 0) {
    bool ok = m_L1aWriter.Write(Event);
    Event->SetAnalysisProgress(MAssembly::c_EventSaver);
    return ok;
  }

  // L2 mode: skip bad events (screening)
  if (m_OutputDataLevel == 2 && Event->IsBad()) {
    m_TotalEventsSkipped++;
    Event->SetAnalysisProgress(MAssembly::c_EventSaver);
    return true;
  }

  // If L2 mode
  if (m_OutputDataLevel == 2) {
    MPhysicalEvent* L2Event = Event->GetPhysicalEvent();
    MComptonEvent* L2Compton = nullptr;

    // Check whether this is a compton event
    if (L2Event != nullptr && L2Event->GetType() == MPhysicalEvent::c_Compton) {
      L2Compton = dynamic_cast<MComptonEvent*>(L2Event);
    }

    //Skip if this is not a Compton event, or if Revan returns a different NHits than Nuclearizer, or if it has more hits than the 10 L2 columns
    // Also skip if it is not a good event
    if (L2Compton == nullptr || L2Compton->IsGoodEvent() == false || L2Event->GetNHits() != Event->GetNHits() || Event->GetNHits() > 10) {
      m_TotalEventsSkipped++;
      Event->SetAnalysisProgress(MAssembly::c_EventSaver);
      return true;
    }
  }

  // Extract event-level data
  double time = 0;
  if (Event->GetTimeRTS() == 0 && Event->GetTimeUTC() != 0) {
    // If UTC time is defined, calculate RTS
    MTime RTS = Event->ComputeRTSfromUTCTime(Event->GetTimeUTC());
    Event->SetTimeRTS(RTS);
    time = RTS.GetAsDouble();
  } else {
    time = Event->GetTimeRTS().GetAsDouble();
  }
  unsigned int numHits = Event->GetNHits();

  // loop through all event, and record the start and end time for TSTART/TSTOP
  if (!m_HasEvents) {
    m_FirstEventTime_RTS = time;
    m_LastEventTime_RTS = time;
    m_HasEvents = true;
  } else {
    if (time < m_FirstEventTime_RTS) m_FirstEventTime_RTS = time;
    if (time > m_LastEventTime_RTS) m_LastEventTime_RTS = time;
  }

  // Event-level metadata defaults
  uint8_t eventType = 0;    // TODO: 0 = unknown/default

  // EVENTCLASS per HEASARC Tech Agreement v1.1
  //   0 = Compton, 1 = photoabsorption, 2 = tracked Compton, 3 = charge particle, 4 = pair, 5 = unknown.
  uint8_t eventClass = 5;   // 5 = unknown
  uint32_t eventID = (uint32_t)Event->GetID();
  
  uint8_t veto = Event->IsVeto() ? 1 : 0;
  std::string quality_flag;

  // L2: fixed-length 10 hit arrays, zero-padded 
  const unsigned int L2_HIT_LEN = 10;
  bool isL2 = (m_OutputDataLevel == 2);
  unsigned int arrayLen = isL2 ? L2_HIT_LEN : numHits;

  // Fixed-length arrays for event-level data (initialize to zeros)
  std::valarray<float> statTest(0.0f, 8);   // new spec changed to 8E
  std::valarray<float> recoilDir(0.0f, 3);
  std::valarray<float> recoilDirErr(0.0f, 3);

  // Hit-level arrays sized to arrayLen (numHits for L1b, fixed 10 for L2)
  std::valarray<uint8_t> seqHitArr((uint8_t)0, arrayLen);
  std::valarray<float> x(0.0f, arrayLen);
  std::valarray<float> y(0.0f, arrayLen);
  std::valarray<float> z(0.0f, arrayLen);
  std::valarray<float> x_err(0.0f, arrayLen);
  std::valarray<float> y_err(0.0f, arrayLen);
  std::valarray<float> z_err(0.0f, arrayLen);
  std::valarray<float> energy(0.0f, arrayLen);
  std::valarray<float> energy_err(0.0f, arrayLen);
  
  // Extract revan reconstruction data if available
  MPhysicalEvent* PE = Event->GetPhysicalEvent();
  if (PE != nullptr) {
    int peType = PE->GetType();

    if (peType == MPhysicalEvent::c_Compton) {
      eventClass = 0;  // 0 = Compton

      MComptonEvent* CE = dynamic_cast<MComptonEvent*>(PE);
      if (CE != nullptr) {

        MVector de = CE->De();
        recoilDir[0] = (float)de.X();
        recoilDir[1] = (float)de.Y();
        recoilDir[2] = (float)de.Z();

        MVector dde = CE->dDe();
        recoilDirErr[0] = (float)dde.X();
        recoilDirErr[1] = (float)dde.Y();
        recoilDirErr[2] = (float)dde.Z();

        // TODO: need to figure out what exactly should be in statTest[0-7]
        statTest[0] = (float)CE->Phi();
        statTest[1] = (float)CE->DeltaTheta();
        statTest[2] = (float)CE->MinLeverArm();
      }

    } else if (peType == MPhysicalEvent::c_Photo) {
      eventClass = 1;  // 1 = photoabsorption
      if (arrayLen > 0) seqHitArr[0] = 1;
    } else {
      eventClass = 5;  // 5 = unknown
    }
  }

  if (m_OutputDataLevel == 1 && Event->IsBad()) {
    std::ostringstream oss;
    Event->StreamBDFlags(oss);
    quality_flag = oss.str();

    std::replace(quality_flag.begin(), quality_flag.end(), '\n', ';');

    if (quality_flag.length() > 64) {
      quality_flag = quality_flag.substr(0, 64);
    }
  }

  // check if PE is Compton event, and the PE-> GetNHits() is the same as the Event->GetNHits()
  bool comptonEvent = (PE != nullptr && PE->GetType() == MPhysicalEvent::c_Compton && PE->GetNHits() == numHits);

  for (unsigned int i = 0; i < numHits; ++i) {
    // For Compton events, get hits from MPhysicalEventHit
    // For photo / unreconstructed events, get hits from MHit
    if (comptonEvent) {
      const MPhysicalEventHit& hit = PE->GetHit(i);
      MVector position = hit.GetPosition();
      x[i] = (float)position.X();
      y[i] = (float)position.Y();
      z[i] = (float)position.Z();

      MVector positionUncertainty = hit.GetPositionUncertainty();
      x_err[i] = (float)positionUncertainty.X();
      y_err[i] = (float)positionUncertainty.Y();
      z_err[i] = (float)positionUncertainty.Z();

      energy[i] = (float)hit.GetEnergy();
      energy_err[i] = (float)hit.GetEnergyUncertainty();

      seqHitArr[i] = (uint8_t)(i + 1); 
    } else {
      MHit* hit = Event->GetHit(i);
      MVector position = hit->GetPosition();
      x[i] = (float)position.X();
      y[i] = (float)position.Y();
      z[i] = (float)position.Z();

      MVector positionResolution = hit->GetPositionResolution();
      x_err[i] = (float)positionResolution.X();
      y_err[i] = (float)positionResolution.Y();
      z_err[i] = (float)positionResolution.Z();

      energy[i] = (float)hit->GetEnergy();
      energy_err[i] = (float)hit->GetEnergyResolution();
    }
  }

  // Add to batch
  m_BatchTIME.push_back(time);
  m_BatchEVENTID.push_back(eventID);
  m_BatchNUMHIT.push_back((uint8_t)numHits);
  m_BatchRECOILDIR.push_back(recoilDir);
  m_BatchRECOILDIR_ERR.push_back(recoilDirErr);
  m_BatchX.push_back(x);
  m_BatchY.push_back(y);
  m_BatchZ.push_back(z);
  m_BatchX_ERR.push_back(x_err);
  m_BatchY_ERR.push_back(y_err);
  m_BatchZ_ERR.push_back(z_err);
  m_BatchENERGY.push_back(energy);
  m_BatchENERGY_ERR.push_back(energy_err);

  // L1b-only columns (EVENTTYPE, EVENTCLASS, STATTEST, VETO, SEQHIT, QUALITY_FLAG)
  if (m_OutputDataLevel == 1) {
    m_BatchEVENTTYPE.push_back(eventType);
    m_BatchEVENTCLASS.push_back(eventClass);
    m_BatchSEQHIT.push_back(seqHitArr);
    m_BatchSTATTEST.push_back(statTest);
    m_BatchVETO.push_back(veto);
    m_BatchQUALITY_FLAG.push_back(quality_flag);
  }

  // L2-only columns
  if (m_OutputDataLevel == 2) {
    m_BatchTOTAL_ENERGY.push_back(energy.sum());

    // calculate the mag and dir from the first 2 hits
    MVector firstHit(x[0], y[0], z[0]);
    MVector secondHit(x[1], y[1], z[1]);
    MVector secondToFirst = firstHit - secondHit;
    MVector direction = secondToFirst.Unit();

    m_BatchFIRST_DISTANCE.push_back((float)secondToFirst.Mag());

    // PSI_SC is the latitude, in Spherical Coordinates
    m_BatchPSI_SC.push_back((float)asin(direction.Z()));

    // CHI_SC is the azimuth, in Spherical Coordinates
    double chi = atan2(direction.Y(), direction.X());
    if (chi < 0) chi += 2*c_Pi;
    m_BatchCHI_SC.push_back((float)chi);

    // Psi-Chi in Spacecraft coords in Cartesian Coordinates - unit vectors
    std::valarray<float> directionArray(0.0f, 3);
    directionArray[0] = (float)direction.X();
    directionArray[1] = (float)direction.Y();
    directionArray[2] = (float)direction.Z();
    m_BatchPSICHI_SC_CART.push_back(directionArray);

    // PHI is the Compton scatter angle
    MComptonEvent* compton = dynamic_cast<MComptonEvent*>(PE);
    m_BatchPHI.push_back((float)compton->Phi());

    // Galactic columns: turn the direction with the spacecraft axes at the event time
    float nan = std::numeric_limits<float>::quiet_NaN();
    float psiGal = nan;
    float chiGal = nan;
    std::valarray<float> galacticArray(nan, 3);
    int row = FindAttitudeRow(time);
    if (row >= 0) {
      MVector xAxis = m_AttitudeXAxis[row];
      MVector zAxis = m_AttitudeZAxis[row];
      MVector yAxis = zAxis.Cross(xAxis);
      MVector galactic = xAxis*direction.X() + yAxis*direction.Y() + zAxis*direction.Z();

      // PSI_GAL is the Galactic latitude, CHI_GAL the Galactic longitude
      double chiGalactic = atan2(galactic.Y(), galactic.X());
      if (chiGalactic < 0) chiGalactic += 2*c_Pi;

      chiGal = (float)chiGalactic;
      psiGal = (float)asin(galactic.Z());
      
      galacticArray[0] = (float)galactic.X();
      galacticArray[1] = (float)galactic.Y();
      galacticArray[2] = (float)galactic.Z();
    }

    m_BatchPSI_GAL.push_back(psiGal);
    m_BatchCHI_GAL.push_back(chiGal);
    m_BatchPSICHI_GAL_CART.push_back(galacticArray);
  }

  m_BatchEventCount++;

  // Write batch if full
  if (m_BatchEventCount >= m_BatchSize) {
    if (FlushBatch() == false) {
      m_IsOK = false;
      return false;
    }
  }

  Event->SetAnalysisProgress(MAssembly::c_EventSaver);

  return true;
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsFITS::FlushBatch()
{
  // Write the current batch to the FITS file

  if (m_BatchEventCount == 0) {
    return true; // Nothing to write
  }

  try {
    // Calculate last row for this batch
    long lastRow = m_BatchStartRow + m_BatchEventCount - 1;

    // L1b has variable-length columns, whose descriptors are rescanned when
    // the table grows. Reserve space for many batches instead of just one.
    if (m_OutputDataLevel == 1 && lastRow > m_ScienceTable->rows()) {
      m_ScienceTable->makeThisCurrent();
      m_ScienceTable->insertRows(m_ScienceTable->rows(), std::max(10000L, lastRow - m_ScienceTable->rows()));
    }

    if (g_Verbosity >= c_Info) {
      cout<< m_XmlTag <<": Writing batch: "<<m_BatchEventCount<<" events (rows "<<m_BatchStartRow<<" to "<<lastRow<<")"<<endl;
    }

    // Write columns common to both L1b and L2
    m_ScienceTable->column("TIME").write(m_BatchTIME, m_BatchStartRow);
    m_ScienceTable->column("EVENTID").write(m_BatchEVENTID, m_BatchStartRow);
    m_ScienceTable->column("NUMHIT").write(m_BatchNUMHIT, m_BatchStartRow);
    m_ScienceTable->column("RECOILDIR").writeArrays(m_BatchRECOILDIR, m_BatchStartRow);
    m_ScienceTable->column("RECOILDIR_ERR").writeArrays(m_BatchRECOILDIR_ERR, m_BatchStartRow);
    m_ScienceTable->column("X").writeArrays(m_BatchX, m_BatchStartRow);
    m_ScienceTable->column("Y").writeArrays(m_BatchY, m_BatchStartRow);
    m_ScienceTable->column("Z").writeArrays(m_BatchZ, m_BatchStartRow);
    m_ScienceTable->column("X_ERR").writeArrays(m_BatchX_ERR, m_BatchStartRow);
    m_ScienceTable->column("Y_ERR").writeArrays(m_BatchY_ERR, m_BatchStartRow);
    m_ScienceTable->column("Z_ERR").writeArrays(m_BatchZ_ERR, m_BatchStartRow);
    m_ScienceTable->column("ENERGY").writeArrays(m_BatchENERGY, m_BatchStartRow);
    m_ScienceTable->column("ENERGY_ERR").writeArrays(m_BatchENERGY_ERR, m_BatchStartRow);

    // Write L1b-only columns
    if (m_OutputDataLevel == 1) {
      m_ScienceTable->column("EVENTTYPE").write(m_BatchEVENTTYPE, m_BatchStartRow);
      m_ScienceTable->column("EVENTCLASS").write(m_BatchEVENTCLASS, m_BatchStartRow);
      m_ScienceTable->column("SEQHIT").writeArrays(m_BatchSEQHIT, m_BatchStartRow);
      m_ScienceTable->column("STATTEST").writeArrays(m_BatchSTATTEST, m_BatchStartRow);
      m_ScienceTable->column("VETO").write(m_BatchVETO, m_BatchStartRow);
      m_ScienceTable->column("QUALITY_FLAG").write(m_BatchQUALITY_FLAG, m_BatchStartRow);
    }

    // Write L2-only columns
    if (m_OutputDataLevel == 2) {
      m_ScienceTable->column("TOTAL_ENERGY").write(m_BatchTOTAL_ENERGY, m_BatchStartRow);
      m_ScienceTable->column("PHI").write(m_BatchPHI, m_BatchStartRow);
      m_ScienceTable->column("PSI_GAL").write(m_BatchPSI_GAL, m_BatchStartRow);
      m_ScienceTable->column("CHI_GAL").write(m_BatchCHI_GAL, m_BatchStartRow);
      m_ScienceTable->column("PSICHI_GAL_CART").writeArrays(m_BatchPSICHI_GAL_CART, m_BatchStartRow);
      m_ScienceTable->column("PSI_SC").write(m_BatchPSI_SC, m_BatchStartRow);
      m_ScienceTable->column("CHI_SC").write(m_BatchCHI_SC, m_BatchStartRow);
      m_ScienceTable->column("PSICHI_SC_CART").writeArrays(m_BatchPSICHI_SC_CART, m_BatchStartRow);
      m_ScienceTable->column("FIRST_DISTANCE").write(m_BatchFIRST_DISTANCE, m_BatchStartRow);
    }

    // Update tracking
    m_TotalEventsWritten += m_BatchEventCount;
    m_BatchStartRow += m_BatchEventCount;

    // Clear batch vectors - scalar columns
    m_BatchTIME.clear();
    m_BatchEVENTID.clear();
    m_BatchEVENTTYPE.clear();
    m_BatchEVENTCLASS.clear();
    m_BatchNUMHIT.clear();
    m_BatchSEQHIT.clear();

    // Clear batch vectors - fixed-length arrays
    m_BatchSTATTEST.clear();
    m_BatchRECOILDIR.clear();
    m_BatchRECOILDIR_ERR.clear();

    // Clear batch vectors - variable-length arrays
    m_BatchX.clear();
    m_BatchY.clear();
    m_BatchZ.clear();
    m_BatchX_ERR.clear();
    m_BatchY_ERR.clear();
    m_BatchZ_ERR.clear();
    m_BatchENERGY.clear();
    m_BatchENERGY_ERR.clear();
    m_BatchVETO.clear();
    m_BatchQUALITY_FLAG.clear();

    // Clear batch vectors - L2-only columns
    m_BatchTOTAL_ENERGY.clear();
    m_BatchPHI.clear();
    m_BatchPSI_GAL.clear();
    m_BatchCHI_GAL.clear();
    m_BatchPSICHI_GAL_CART.clear();
    m_BatchPSI_SC.clear();
    m_BatchCHI_SC.clear();
    m_BatchPSICHI_SC_CART.clear();
    m_BatchFIRST_DISTANCE.clear();

    m_BatchEventCount = 0;

    return true;

  } catch (const CCfits::FitsException& e) {
    if (g_Verbosity >= c_Error) cout<<m_XmlTag<<": Error writing FITS batch"<<e.message()<<endl;
    return false;
  }
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsFITS::Finalize()
{
  // Finalize the module

  if (m_OutputDataLevel == 0) {
    m_L1aWriter.Close();
    MModule::Finalize();
    return;
  }

  // Write any remaining events in the batch
  if (m_BatchEventCount > 0) {
    FlushBatch();
  }

  if (m_OutputDataLevel == 1 && m_ScienceTable != nullptr && m_ScienceTable->rows() > m_TotalEventsWritten) {
    try {
      // Remove the reserved rows which did not receive events.
      m_ScienceTable->makeThisCurrent();
      m_ScienceTable->deleteRows(m_TotalEventsWritten + 1, m_ScienceTable->rows() - m_TotalEventsWritten);
    } catch (const CCfits::FitsException& e) {
      if (g_Verbosity >= c_Error) cout << m_XmlTag << ": Trim rows error: " << e.message() << endl;
    }
  }

  // Update time-related header keywords with actual values from event data: TSTART, TSTOP, DATE-OBS, DATE-END
  if (m_HasEvents && m_ScienceTable != nullptr && m_PrimaryHDU != nullptr) {
    try {
      // Mission epoch is 2025-01-01 00:00:00 UTC
      const time_t MISSION_EPOCH_UNIX = 1735689600;

      time_t startUnix = MISSION_EPOCH_UNIX + (time_t)m_FirstEventTime_RTS;
      time_t stopUnix = MISSION_EPOCH_UNIX + (time_t)m_LastEventTime_RTS;

      //convert to ISO string
      char startBuf[32], stopBuf[32];
      strftime(startBuf, sizeof(startBuf), "%Y-%m-%dT%H:%M:%S", gmtime(&startUnix));
      strftime(stopBuf, sizeof(stopBuf), "%Y-%m-%dT%H:%M:%S", gmtime(&stopUnix));

      // Update primary HDU
      m_PrimaryHDU->addKey("DATE-OBS", string(startBuf), "Start Date");
      m_PrimaryHDU->addKey("DATE-END", string(stopBuf), "Stop Date");

      // Update science table HDU
      m_ScienceTable->addKey("DATE-OBS", string(startBuf), "Start Date");
      m_ScienceTable->addKey("DATE-END", string(stopBuf), "Stop Date");
      m_ScienceTable->addKey("TSTART", m_FirstEventTime_RTS, "[s] Observation start");
      m_ScienceTable->addKey("TSTOP", m_LastEventTime_RTS, "[s] Observation stop");

      // Also update OBS_ID to match the start date (YYYYMMDD format)
      char obsIdBuf[16];
      strftime(obsIdBuf, sizeof(obsIdBuf), "%Y%m%d", gmtime(&startUnix));
      m_PrimaryHDU->addKey("OBS_ID", string(obsIdBuf), "Observation ID");
      m_ScienceTable->addKey("OBS_ID", string(obsIdBuf), "Observation ID");

      // Update GTI HDU
      if (m_GTITable != nullptr) {
        m_GTITable->addKey("DATE-OBS", string(startBuf), "Start date of observations");
        m_GTITable->addKey("DATE-END", string(stopBuf), "End date of observations");
        m_GTITable->addKey("TSTART", m_FirstEventTime_RTS, "[s] Observation start");
        m_GTITable->addKey("TSTOP", m_LastEventTime_RTS, "[s] Observation stop");
        m_GTITable->addKey("OBS_ID", string(obsIdBuf), "Observation ID");

        // Write the GTI rows from the SAA file
        if (m_SAAFileName != "") {
          WriteGTI();
        }
      }

      if (g_Verbosity >= c_Info) {
        cout<<m_XmlTag<<": Updated time headers — DATE-OBS="<<startBuf
            <<", DATE-END="<<stopBuf<<", TSTART="<<m_FirstEventTime_RTS
            <<", TSTOP="<<m_LastEventTime_RTS<<endl;
      }
    } catch (const CCfits::FitsException& e) {
      if (g_Verbosity >= c_Error) {
        cout<<m_XmlTag<<": Error updating time headers: "<<e.message()<<endl;
      }
    }
  }

  // CHECKSUM and DATASUM keywords on every HDU 
  if (m_FITSFile != nullptr) {
    try {
      m_FITSFile->pHDU().writeChecksum();
      if (m_ScienceTable != nullptr) {
        m_ScienceTable->writeChecksum();
      }
      if (m_GTITable != nullptr) {
        m_GTITable->writeChecksum();
      }
    } catch (const CCfits::FitsException& e) {
      if (g_Verbosity >= c_Error) {
        cout<<m_XmlTag<<": writeChecksum error: "<<e.message()<<endl;
      }
    }
  }

  MModule::Finalize();

  if (g_Verbosity >= c_Info) {
    string levelStr = (m_OutputDataLevel == 2) ? "L2" : "L1b";
    cout<< m_XmlTag <<": MModuleSaverMeasurementsFITS ("<<levelStr<<")"<<endl;
    cout<< m_XmlTag <<":   * total events written: "<<m_TotalEventsWritten<<endl;
    if (m_OutputDataLevel == 2) {
      cout<< m_XmlTag <<":   * total events skipped (screening): "<<m_TotalEventsSkipped<<endl;
    }
  }

  // Close the FITS file (CCfits automatically closes on delete)
  if (m_FITSFile != nullptr) {
    delete m_FITSFile;
    m_FITSFile = nullptr;
  }
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsFITS::ReadXmlConfiguration(MXmlNode* Node)
{
  //! Read the configuration data from an XML node

  MXmlNode* FileNameNode = Node->GetNode("FileName");
  if (FileNameNode != nullptr) {
    m_FileName = FileNameNode->GetValue();
  }
  MXmlNode* SAAFileNameNode = Node->GetNode("SAAFileName");
  if (SAAFileNameNode != nullptr) {
    m_SAAFileName = SAAFileNameNode->GetValue();
  }
  MXmlNode* AttitudeFileNameNode = Node->GetNode("AttitudeFileName");
  if (AttitudeFileNameNode != nullptr) {
    m_AttitudeFileName = AttitudeFileNameNode->GetValue();
  }
  return true;
}


////////////////////////////////////////////////////////////////////////////////


MXmlNode* MModuleSaverMeasurementsFITS::CreateXmlConfiguration()
{
  //! Create an XML node tree from the configuration

  MXmlNode* Node = new MXmlNode(0, m_XmlTag);
  new MXmlNode(Node, "FileName", m_FileName);
  new MXmlNode(Node, "SAAFileName", m_SAAFileName);
  new MXmlNode(Node, "AttitudeFileName", m_AttitudeFileName);


  return Node;
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsFITS::ShowOptionsGUI()
{
  //! Show the options GUI

  MGUIOptionsSaverMeasurementsFITS* Options = new MGUIOptionsSaverMeasurementsFITS(this);
  Options->Create();
  gClient->WaitForUnmap(Options);
}


// MModuleSaverMeasurementsFITS.cxx: the end...
////////////////////////////////////////////////////////////////////////////////
