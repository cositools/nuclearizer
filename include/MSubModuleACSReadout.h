/*
 * MSubModuleACSReadout.h
 *
 * Copyright (C) by Andreas Zoglauer, Valentina Fioretti.
 * All rights reserved.
 *
 * Please see the source-file for the copyright-notice.
 *
 */


#ifndef __MSubModuleACSReadout__
#define __MSubModuleACSReadout__


////////////////////////////////////////////////////////////////////////////////


// Standard libs:
#include <map>

// ROOT libs:

// MEGAlib libs:
#include "MGlobal.h"
#include "MSubModule.h"
#include "MReadOutElementVoxel3D.h"

// Forward declarations:


////////////////////////////////////////////////////////////////////////////////


class MSubModuleACSReadout : public MSubModule
{
  // public interface:
 public:
  //! Default constructor
  MSubModuleACSReadout();

  //! No copy constructor
  MSubModuleACSReadout(const MSubModuleACSReadout&) = delete;
  //! No copy assignment
  MSubModuleACSReadout& operator=(const MSubModuleACSReadout&) = delete;
  //! No move constructor
  MSubModuleACSReadout(MSubModuleACSReadout&&) = delete;
  //! No move assignment
  MSubModuleACSReadout& operator=(MSubModuleACSReadout&&) = delete;

  //! Default destructor
  virtual ~MSubModuleACSReadout();

  //! Set the ACS energy calibration file name
  void SetACSEnergyCalibrationFileName(const MString& FileName)
  {
    m_ACSEnergyCalibrationFileName = FileName;
  }

  //! Return the ACS energy calibration file name
  MString GetACSEnergyCalibrationFileName() const
  {
    return m_ACSEnergyCalibrationFileName;
  }

  //! Initialize the module
  virtual bool Initialize();

  //! Clear event data from the module
  virtual void Clear();

  //! Convert the ACS hit energies into ADC values
  virtual bool AnalyzeEvent(MReadOutAssembly* Event);

  //! Finalize the module
  virtual void Finalize();

  //! Read the configuration data from an XML node
  virtual bool ReadXmlConfiguration(MXmlNode* Node);

  //! Create an XML node tree from the configuration
  virtual MXmlNode* CreateXmlConfiguration(MXmlNode* Node);

  // protected methods:
 protected:
  //! Read and parse the ACS readout calibration CSV file
  bool ParseACSReadoutFile();

  //! Compute ADC from the calibration ADC = A*Energy^2 + B*Energy + C
  double GetADC(double Energy, const MString& DetectorID, unsigned int CrystalID);

  // private methods:
 private:


  // protected members:
 protected:
  //! ACS readout calibration file name
  MString m_ACSEnergyCalibrationFileName;

  // private members:
 private:
  //! Calibration data for ADC = A*Energy^2 + B*Energy + C
  struct ACSEnergyCalibration
  {
    //! Quadratic coefficient A
    double m_QuadraticCoefficient = 0.0;
    //! Linear coefficient B
    double m_LinearCoefficient = 0.0;
    //! Constant coefficient C
    double m_ConstantCoefficient = 0.0;
  };

  //! Calibration indexed by crystal-only MReadOutElementVoxel3D keys (detector ID + crystal ID)
  std::map<MReadOutElementVoxel3D, ACSEnergyCalibration> m_ACSEnergyCalibration;

  //! Number of columns expected in the NRL ACS calibration CSV
  static constexpr unsigned int m_NumberOfCSVColumns = 16;

  //! CSV column containing the detector/crystal identifier
  static constexpr unsigned int m_ChannelIdentifierColumn = 2;

  //! CSV column containing the quadratic calibration coefficient
  static constexpr unsigned int m_QuadraticCoefficientColumn = 8;

  //! CSV column containing the linear calibration coefficient
  static constexpr unsigned int m_LinearCoefficientColumn = 10;

  //! CSV column containing the constant calibration coefficient
  static constexpr unsigned int m_ConstantCoefficientColumn = 12;

  //! Maximum value of the 14-bit ADC
  static constexpr double m_MaxADCRange = 16383.0;



#ifdef ___CLING___
 public:
  ClassDef(MSubModuleACSReadout, 0) // no description
#endif

};

#endif


////////////////////////////////////////////////////////////////////////////////


