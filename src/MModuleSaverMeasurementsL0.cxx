/*
 * MModuleSaverMeasurementsL0.cxx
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
// MModuleSaverMeasurementsL0
//
////////////////////////////////////////////////////////////////////////////////


// Include the header:
#include "MModuleSaverMeasurementsL0.h"

// Standard libs:
#include <cstring>
using namespace std;

// ROOT libs:
#include "TGClient.h"

// MEGAlib libs:
#include "MStripHit.h"

// Nuclearizer libs:
#include "MGUIOptionsSaverMeasurementsL0.h"
#include "MEventTypeClassifier.h"
#include "MModuleLoaderMeasurements.h"


////////////////////////////////////////////////////////////////////////////////


#ifdef ___CLING___
ClassImp(MModuleSaverMeasurementsL0)
#endif


////////////////////////////////////////////////////////////////////////////////


MModuleSaverMeasurementsL0::MModuleSaverMeasurementsL0() : MModule()
{
  // Construct an instance of MModuleSaverMeasurementsL0

  // Set all module relevant information

  // Set the module name --- has to be unique
  m_Name = "Save events to L0 binary (DD packets)";

  // Set the XML tag --- has to be unique --- no spaces allowed
  m_XmlTag = "XmlTagSaverMeasurementsL0";

  // Set all modules, which have to be done before this module:
  // The L0 saver writes simulated events into a binary file - requires an event loader and the detector effects engine module before it
  // The DEE must be immediately before it
  AddPreceedingModuleType(MAssembly::c_EventLoader);
  AddPreceedingModuleType(MAssembly::c_DetectorEffectsEngine, true, true);

  // Set all types this modules handles
  AddModuleType(MAssembly::c_EventSaver);

  // Allow multiple savers per sequence
  SetTypeExclusive(false);

  // Set if this module has an options GUI
  m_HasOptionsGUI = true;

  // Allow the use of multiple threads and instances
  m_AllowMultiThreading = true;
  m_AllowMultipleInstances = false;

  m_SequenceCount = 0;
  m_TotalEventsWritten = 0;
  m_StripMapLoaded = false;
}


////////////////////////////////////////////////////////////////////////////////


MModuleSaverMeasurementsL0::~MModuleSaverMeasurementsL0()
{
  // Delete this instance of MModuleSaverMeasurementsL0
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsL0::Initialize()
{
  // Initialize the module

  if (m_FileName == "") {
    if (g_Verbosity >= c_Error) cout << m_XmlTag << ": No output file name specified." << endl;
    return false;
  }

  // Open the output file in binary mode
  m_OutFile.open(string(m_FileName), ios::out | ios::binary);
  if (!m_OutFile.is_open()) {
    if (g_Verbosity >= c_Error) cout << m_XmlTag << ": Unable to open output file: " << m_FileName << endl;
    return false;
  }

  if (m_FileNameStripMap == "") {
    if (g_Verbosity >= c_Error) cout << m_XmlTag << ": Strip map file name is required but not set." << endl;
    return false;
  }
  if (m_StripMap.Open(m_FileNameStripMap) == false) {
    if (g_Verbosity >= c_Error) cout << m_XmlTag << ": Failed to open strip map file: " << m_FileNameStripMap << endl;
    return false;
  }
  m_StripMapLoaded = true;

  m_DetectorIDsInGeometry = MModuleLoaderMeasurements::GetDetectorIDsFromGeometry(m_Geometry);

  m_SequenceCount = 0;
  m_TotalEventsWritten = 0;

  return MModule::Initialize();
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsL0::WriteUInt16BE(uint16_t value)
{
  // initialize a 2 bytes array
  uint8_t bytes[2];
  bytes[0] = (value >> 8) & 0xFF;
  bytes[1] = value & 0xFF;
  m_OutFile.write(reinterpret_cast<char*>(bytes), 2);
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsL0::WriteUInt32BE(uint32_t value)
{
  // initialize a 4 bytes array
  uint8_t bytes[4];
  bytes[0] = (value >> 24) & 0xFF;
  bytes[1] = (value >> 16) & 0xFF;
  bytes[2] = (value >> 8) & 0xFF;
  bytes[3] = value & 0xFF;

  // write the 4 bytes into the file
  m_OutFile.write(reinterpret_cast<char*>(bytes), 4);
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsL0::WriteCCSDSPrimaryHeader(uint16_t apid, uint16_t seqCount, uint16_t dataLength)
{
  // Write 6-byte CCSDS Primary Header
  // Byte 0-1: Pkt Version 3 bits | Packet Type 1 bit | SecHdrFlag 1 bit | APID 11 bits
  // Byte 2-3: SeqFlags 2 bits | SeqCount 14 bits
  // Byte 4-5: PacketDataLength 2 bytes

  // Version: 0, Packet type: 0, secHdrFlag: 1, and APID (11bits)
  uint16_t word0 = 0x0800 | (apid & 0x7FF);
  WriteUInt16BE(word0);

  // SeqFlags: 11 (standalone Pkt) (2 bits), and Sequence Count
  uint16_t word1 = 0xC000 | (seqCount & 0x3FFF);
  WriteUInt16BE(word1);

  // Word 2: Packet Data Length = len(bytes after primary header) - 1
  WriteUInt16BE(dataLength);
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsL0::WriteSecondaryHeader(uint32_t seconds, uint32_t subseconds)
{
  // Write 8-byte Secondary Header (packet time: sec (4 bytes), and subsecond (4 bytes))
  WriteUInt32BE(seconds);
  WriteUInt32BE(subseconds);
}


////////////////////////////////////////////////////////////////////////////////

// bitstream: Hit Data Array
// bitOffset: Track where am I in the bitStream as I pack hits one after another. Ensure no padding.
// bits: it is the actaully bits that needed to insert into the bit array, Hit Type 0: 44 bits, ...
// numBits: Number of bits
void MModuleSaverMeasurementsL0::PackBitsIntoBitstream(std::vector<uint8_t>& bitstream, int& bitOffset, uint64_t bits, int numBits)
{
  for (int i = numBits - 1; i >= 0; --i) {
    // Find which byte am I at
    int byteIndex = bitOffset / 8;
    // Find which bite am I at
    int bitIndex = 7 - (bitOffset % 8);

    // Ensure we have enough bytes
    while (bitstream.size() <= (size_t)byteIndex) {
      bitstream.push_back(0);
    }

    // Extract the bit and set it
    uint8_t bit = (bits >> i) & 1;
    bitstream[byteIndex] |= (bit << bitIndex);

    bitOffset++;
  }
}


////////////////////////////////////////////////////////////////////////////////


uint64_t MModuleSaverMeasurementsL0::EncodeNormalHit(int stripID, bool fastTiming, int adc, int tac)
{
  // A normal strip hit (Type 0x0) - 44 bits
  // Format: HitType: 4 bits + Timing Type: 1 bit + StripID: 11 bits + ADC Data: 14 bits + TAC Data: 14 bits
  // Returns 44 bits packed into the lower bits of a uint64_t

  uint64_t hitType = 0x0;
  uint64_t strip = stripID & 0x7FF;      // 11 bits
  uint64_t dt = fastTiming ? 1 : 0;      // 1 bit
  uint64_t eng = adc & 0x3FFF;           // 14 bits
  uint64_t tim = tac & 0x3FFF;           // 14 bits

  // Pack bits: [HitType:4][TimingType:1][StripID:11][Energy:14][TimingData:14] = 44 bits
  uint64_t encoded = (hitType << 40) | (dt << 39) | (strip << 28) | (eng << 14) | tim;

  return encoded;
}


////////////////////////////////////////////////////////////////////////////////


uint64_t MModuleSaverMeasurementsL0::EncodeNeighborHit(int stripID, bool fastTiming, int adc, int tac)
{
  // A neighboring strip hit (Type 0x1) - 36 bits
  // Format: HitType: 4 bits + Timing Type: 1 bit + StripID: 11 bits + ADC Data: 10 bits + TAC Data: 10 bits
  // Returns 36 bits packed into the lower bits of a uint64_t

  uint64_t hitType = 0x1;
  uint64_t strip = stripID & 0x7FF;      // 11 bits
  uint64_t dt = fastTiming ? 1 : 0;      // 1 bit
  uint64_t eng = adc & 0x3FF;            // 10 bits
  uint64_t tim = tac & 0x3FF;            // 10 bits

  // Pack bits: [HitType:4][TimingType:1][StripID:11][Energy:10][TimingData:10] = 36 bits
  uint64_t encoded = (hitType << 32) | (dt << 31) | (strip << 20) | (eng << 10) | tim;

  return encoded;
}


////////////////////////////////////////////////////////////////////////////////


uint32_t MModuleSaverMeasurementsL0::EncodeGuardRingHit(int stripID, int adc)
{
  // A guard ring hit (Type 0x2) - 24 bits
  // Format: HitType: 4 bits + StripID: 5 bits + ADC Data: 14 bits + Pad: 1 bit
  // Returns 24 bits packed into the lower bits of a uint32_t

  uint32_t hitType = 0x2;
  uint32_t strip = stripID & 0x1F;        // 5 bits
  uint32_t eng = adc & 0x3FFF;            // 14 bits

  // Pack bits: [HitType:4][StripID:5][Energy:14][Pad:1] = 24 bits
  uint32_t encoded = (hitType << 20) | (strip << 15) | (eng << 1) | 0;

  return encoded;
}


////////////////////////////////////////////////////////////////////////////////


uint8_t MModuleSaverMeasurementsL0::GetEventType(MReadOutAssembly* Event)
{
  return MEventTypeClassifier::Classify(Event);
}


////////////////////////////////////////////////////////////////////////////////


uint8_t MModuleSaverMeasurementsL0::GetStatusByte(uint8_t EventType)
{
  // Status byte of the HITS field:
  //   bit 3: soft veto, bit 2: hard veto, bit 1: to be continued packet, bit 0: packet with no FLAG
  uint8_t Status = 0;
  if (EventType >= 0x06 && EventType <= 0x08) {
    Status = 0x04;
  } else if (EventType >= 0x09 && EventType <= 0x0B) {
    Status = 0x08;
  }
  return Status;
}


////////////////////////////////////////////////////////////////////////////////

// reusable write event method
void MModuleSaverMeasurementsL0::WriteEventPacket(uint32_t Seconds, uint32_t Subseconds, uint32_t TruncTime, uint8_t Status, uint8_t HitCount, const std::vector<uint8_t>& HitData, uint8_t EventType)
{
  // calculate the length of the hit data in bytes 
  uint16_t hitDataLength = HitData.size();
  uint16_t packetDataLength = 8 + 4 + 2 + 1 + hitDataLength - 1;

  // Write CCSDS Primary Header
  WriteCCSDSPrimaryHeader(APID_DD, m_SequenceCount, packetDataLength);
  m_SequenceCount = (m_SequenceCount + 1) & 0x3FFF;

  // Write Secondary Header
  WriteSecondaryHeader(Seconds, Subseconds);

  // Write TRUNC_TIME (4 bytes)
  WriteUInt32BE(TruncTime);

  // Write status byte (1 byte)
  m_OutFile.write(reinterpret_cast<char*>(&Status), 1);

  // Write HITS number of hits (1 byte)
  m_OutFile.write(reinterpret_cast<char*>(&HitCount), 1);

  // Write ETYPE (1 byte)
  m_OutFile.write(reinterpret_cast<char*>(&EventType), 1);

  // Write HIT_DATA
  if (!HitData.empty()) {
    m_OutFile.write(reinterpret_cast<const char*>(HitData.data()), HitData.size());
  }
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsL0::AnalyzeEvent(MReadOutAssembly* Event)
{
  // Write this event as a DD packet

  // set/get eventTime from either the UTC time or the RTS time
  MTime eventTime;
  if (Event->GetTimeRTS() == 0 && Event->GetTimeUTC() != 0) {
    eventTime = Event->ComputeRTSfromUTCTime(Event->GetTimeUTC());
    Event->SetTimeRTS(eventTime);
  } else {
    eventTime = Event->GetTimeRTS();
  }

  // Save time in GPS format
  MTime gpsTime = Event->ComputeGPSfromRTSTime(eventTime);
  uint32_t eventSeconds = (uint32_t)gpsTime.GetAsSeconds();
  uint32_t eventNanoseconds = (uint32_t)gpsTime.GetNanoSeconds();

  // CCSDS secondary header subseconds are 40 MHz DCB ticks (25 ns each)
  uint32_t subsec40MHz = eventNanoseconds / 25;

  // Convert to TRUNC_TIME format: 10 bits seconds + 22 bits 4MHz subseconds
  uint32_t seconds10bit = eventSeconds & 0x3FF;
  uint32_t subsec4MHz = (eventNanoseconds * 4) / 1000;
  uint32_t truncTime = (seconds10bit << 22) | (subsec4MHz & 0x3FFFFF);

  uint8_t etype = GetEventType(Event);
  uint8_t status = GetStatusByte(etype);

  // Collect all strip hits and pack them into a continuous bit stream
  unsigned int numHits = Event->GetNStripHits();
  std::vector<uint8_t> hitData;
  int bitOffset = 0;
  unsigned int hitsInEvent = 0;

  for (unsigned int i = 0; i < numHits; ++i) {
    MStripHit* hit = Event->GetStripHit(i);

    // Get strip info
    unsigned int detID = hit->GetDetectorID();
    unsigned int stripNum = hit->GetStripID();
    
    // Skipping hits where its detector are not in the geometry (same as L0 loader)
    if (m_DetectorIDsInGeometry.empty() == false && m_DetectorIDsInGeometry.count(detID) == 0) {
      if (g_Verbosity >= c_Error) {
        cout<<m_XmlTag<<": Event "<<Event->GetID()<<": detector "<<detID<<" is not in the geometry; skipping this hit"<<endl;
      }
      continue;
    }

    // if no read-out ID in the strip map, the hit is not valid
    if (m_StripMap.HasROIDetSideStrip(detID, hit->IsLowVoltageStrip(), stripNum) == false) {
      if (g_Verbosity >= c_Warning) {
        cout<<m_XmlTag<<": Event "<<Event->GetID()<<": detector "<<detID<<(hit->IsLowVoltageStrip() ? " LV" : " HV")
            <<" strip "<<stripNum<<" is not in the strip map; skipping this hit"<<endl;
      }
      continue;
    }
    int stripID = (int)m_StripMap.GetReadOutID(detID, hit->IsLowVoltageStrip(), stripNum);
    bool fastTiming = hit->HasFastTiming();
    int adc = (int)hit->GetADCUnits();
    int tac = (int)hit->GetTAC();

    // hitData reached MAX_HITS_PER_EVENT (currently 255), flush the hitData into the event, and continue the rest in the next packet
    if (hitsInEvent == MAX_HITS_PER_EVENT) {
      WriteEventPacket(eventSeconds, subsec40MHz, truncTime, status | STATUS_TO_BE_CONTINUED, hitsInEvent, hitData, etype);
      hitData.clear();
      bitOffset = 0;
      hitsInEvent = 0;
    }

    if (hit->IsGuardRing()) {
      uint32_t encoded = EncodeGuardRingHit(stripID, adc);
      PackBitsIntoBitstream(hitData, bitOffset, encoded, 24);
    } else if (hit->IsNearestNeighbor()) {
      uint64_t encoded = EncodeNeighborHit(stripID, fastTiming, adc, tac);
      PackBitsIntoBitstream(hitData, bitOffset, encoded, 36);
    } else {
      uint64_t encoded = EncodeNormalHit(stripID, fastTiming, adc, tac);
      PackBitsIntoBitstream(hitData, bitOffset, encoded, 44);
    }
    ++hitsInEvent;
  }

  // Write the rest of the hitData into packet
  WriteEventPacket(eventSeconds, subsec40MHz, truncTime, status, hitsInEvent, hitData, etype);

  Event->SetAnalysisProgress(MAssembly::c_EventSaver);
  m_TotalEventsWritten++;

  return true;
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsL0::Finalize()
{
  // Finalize the module

  MModule::Finalize();

  if (g_Verbosity >= c_Info) {
    cout << m_XmlTag << ": MModuleSaverMeasurementsL0" << endl;
    cout << m_XmlTag << ":   * total events written: " << m_TotalEventsWritten << endl;
  }

  // Close the output file
  if (m_OutFile.is_open()) {
    m_OutFile.close();
  }
}


////////////////////////////////////////////////////////////////////////////////


bool MModuleSaverMeasurementsL0::ReadXmlConfiguration(MXmlNode* Node)
{
  //! Read the configuration data from an XML node

  MXmlNode* FileNameNode = Node->GetNode("FileName");
  if (FileNameNode != nullptr) {
    m_FileName = FileNameNode->GetValue();
  }

  MXmlNode* StripMapNode = Node->GetNode("FileNameStripMap");
  if (StripMapNode != nullptr) {
    m_FileNameStripMap = StripMapNode->GetValue();
  }

  return true;
}


////////////////////////////////////////////////////////////////////////////////


MXmlNode* MModuleSaverMeasurementsL0::CreateXmlConfiguration()
{
  //! Create an XML node tree from the configuration

  MXmlNode* Node = new MXmlNode(0, m_XmlTag);
  new MXmlNode(Node, "FileName", m_FileName);
  new MXmlNode(Node, "FileNameStripMap", m_FileNameStripMap);

  return Node;
}


////////////////////////////////////////////////////////////////////////////////


void MModuleSaverMeasurementsL0::ShowOptionsGUI()
{
  //! Show the options GUI

  MGUIOptionsSaverMeasurementsL0* Options = new MGUIOptionsSaverMeasurementsL0(this);
  Options->Create();
  gClient->WaitForUnmap(Options);
}


// MModuleSaverMeasurementsL0.cxx: the end...
////////////////////////////////////////////////////////////////////////////////
