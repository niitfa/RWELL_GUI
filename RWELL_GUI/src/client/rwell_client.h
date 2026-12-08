#ifndef RWELL_CLIENT_H
#define RWELL_CLIENT_H

#include "tcp_client.h"
#include <vector>

enum class RWELLSensitivity
{
    Low = 2,
    Medium = 1,
    High = 0
};

// command list and sequence as it is in MCU program
enum RWELLCommandCode
{
    Empty = 0x00,
    Set_HV = 0x01,
    Set_Band = 0x02,
    Enable_HV = 0x03,   // включить ВН (как Enable_HV_A в RSCAN DOSE)
    Disable_HV = 0x04   // выключить ВН (как Disable_HV_A в RSCAN DOSE)
};

// value list and sequence as it is in MCU program
enum RWELLValueCode
{
   	Message_Num,
    ADC_DR,
    HV_Out,
    Pressure,
    Temperature,
    Band,
    Pressure_Raw,
    Temperature_Raw,
    Version_Major,
    Version_Minor,
	Size 
};

class RWELLClient : public TCPClient
{
    static const int kRxBufferSize = 64;
    static const int kTxBufferSize = 12;

    struct ValueAddress
    {
        uint32_t offset;
        uint32_t size;
    };

    std::vector<ValueAddress> map;
    uint8_t tx[kTxBufferSize];

public:
    RWELLClient(std::string ip, uint16_t port);
    ~RWELLClient();
    int getMessageNum();
    int getADCValue();
    int getHV();
    int getPressure();
    int getTemperature();
    int8_t getBand();
    int getRawPressure();
    int getRawTemperature();
    int getVersionMajor();
    int getVersionMinor();
    void setHV(uint16_t volt);
    void setSensitivity(uint8_t sensitivity);
    void enableHV(bool enable);
private:
    void setCommand(int code, int param_1, int param_2);
};

#endif
