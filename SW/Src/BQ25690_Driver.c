/*
 * BQ25690_Driver.c
 *
 *  Created on: 2026. okt. 21.
 *      Author: Benjamin
 */

#include "BQ25690_Types.h"
#include "BQ25690_Driver.h"
#include "main.h"
#include "I2C.h"

typedef enum eBqStates
{
    BqState_Read,
    BqState_WaitI2c,
    BqState_Write_DisableCharge,
    BqState_WriteRegs,
    BqState_Write_EnableCharge,
} dtBqStates;

typedef enum eRegPositions
{
    Reg00 = 0,
    Reg02 = 1,
    Reg04,
    Reg06,
    Reg08,
    Reg0A,
    Reg0C,
    Reg0E,
    Reg0F,
    Reg10,
    Reg11,
    Reg12,
    Reg13,
    Reg14,
    Reg15,
    Reg16,
    Reg17,
    Reg18,
    Reg19,
    Reg1A,
    Reg1B,
    Reg1C,
    Reg1D,
    Reg1E,
    Reg1F,
    Reg20,
    Reg21,
    Reg22,
    Reg23,
    Reg24,
    Reg26,
};

static uint32 Timestamp;
static uint32 WriteTs;
static dtBQ25690 BQ25690;
static dtBqStates BqState;
static dtBqInfo BqInfo;
static uint8 reg_addr = 0x0;
static int8 i2c_session;
static const uint32 RegLenMap = 0x2000007F; //the bit position represents the register number the bit +1 is the length;
static uint32 RegUpdateSignal;

static void ProcessRegisters(void)
{
    BqInfo.VSYSMIN      = BQ25690.REG00.B.VSYSMIN   * 20;
    BqInfo.ICHG         = BQ25690.REG02.B.ICHG      * 20;
    BqInfo.VREG         = BQ25690.REG04.B.VREG      * 10;
    BqInfo.IINDPM       = BQ25690.REG06.B.IINDPM    * 20;
    BqInfo.VINDPM       = BQ25690.REG08.B.VINDPM    * 20;
    BqInfo.IPRECHG      = BQ25690.REG0E.B.IPRECHG   * 20;
    BqInfo.ITERM        = BQ25690.REG0F.B.ITERM     * 20;
    BqInfo.Fsw          = BQ25690.REG16.B.FSW;
    BqInfo.Vchg_pin     = BQ25690.REG1B.B.VCHG_PIN;
    BqInfo.Cell_pin     = BQ25690.REG1B.B.CELL_PIN;
    BqInfo.Ichg_pin     = BQ25690.REG1C.B.ICHG_PIN;
    BqInfo.PG_stat      = BQ25690.REG1D.B.PG_STAT;
    BqInfo.Iindpm_stat  = BQ25690.REG1D.B.IINDPM_STAT;
    BqInfo.Vindpm_stat  = BQ25690.REG1D.B.VINDPM_STAT;
    BqInfo.Treg_stat    = BQ25690.REG1D.B.TREG_STAT;
    BqInfo.Charge_stat  = BQ25690.REG1D.B.CHARGE_STAT;
    BqInfo.ICO_stat     = BQ25690.REG1E.B.ICO_STAT;
    BqInfo.TS_stat      = BQ25690.REG1E.B.TS_STAT;
    BqInfo.Vin_OVP_Fault= BQ25690.REG1F.B.VIN_OVP_STAT;
    BqInfo.BAT_Fault    = BQ25690.REG1F.B.BAT_FAULT_STAT;
    BqInfo.CHG_TMR_Fault= BQ25690.REG1F.B.CHG_TMR_STAT;
    BqInfo.CV_TMR_Fault = BQ25690.REG1F.B.CV_TMR_STAT;
    BqInfo.T_SHUT_Fault = BQ25690.REG1F.B.TSHUT_STAT;
    BqInfo.ICHG_Overwrite = BQ25690.REG1C.B.ICHG_PIN_OVERRIDE;
    BqInfo.EN_CHG       = BQ25690.REG13.B.EN_CHG;
}

static void BQ25690_UpdateWd(void)
{
    BQ25690.REG12.B.WD_RST = 1;
    RegUpdateSignal |= (1 << Reg12);
}

void BQ25690_Runnable(void)
{
    switch(BqState)
    {
        case BqState_Read:
            if(TimePassed(WriteTs, 1000))
            {
                BQ25690_UpdateWd();
                WriteTs = SysTime();
            }
            if(RegUpdateSignal != 0)
            {
                if(I2C_Result(I2C1, i2c_session) != Busy)
                {
                    uint32 reg_signal = 1;
                    uint8 length = 0;
                    reg_addr = 0;
                    while((RegUpdateSignal & reg_signal) == 0)
                    {
                        length = ((RegLenMap & reg_signal) != 0) + 1;
                        reg_addr += length;
                        reg_signal <<= 1;
                    }
                    i2c_session = I2C_Start(I2C1, I2C_Write, 0x6A, &reg_addr, 1, ((uint8*)&BQ25690) + reg_addr, length);
                    BqState = BqState_WaitI2c;
                    RegUpdateSignal &= ~reg_signal;
                }
            }
            else if(TimePassed(Timestamp, 100))
            {
                if(I2C_Result(I2C1, i2c_session) != Busy)
                {
                    Timestamp = SysTime();
                    reg_addr = 0;
                    i2c_session = I2C_Start(I2C1, I2C_Read, 0x6A, &reg_addr, 1, (uint8*)&BQ25690, sizeof(dtBQ25690));
                    BqState = BqState_WaitI2c;
                }
            }
            break;
        case BqState_Write_DisableCharge:
            break;
        case BqState_WriteRegs:
            break;
        case BqState_Write_EnableCharge:
            break;
        case BqState_WaitI2c:
            dtI2cSessionResult result = I2C_Result(I2C1, i2c_session);
            if(result != Busy)
            {
                if(result == Done)
                {
                    ProcessRegisters();
                }
                BqState = BqState_Read;
            }
            break;
    }

}

const dtBqInfo* BQ25690_GetInfo(void)
{
    return &BqInfo;
}

void BQ25690_IncreaseIINDPM(void)
{
    BQ25690.REG06.B.IINDPM++;
    RegUpdateSignal |= (1<<Reg06);
}

void BQ25690_DecreaseIINDPM(void)
{
    BQ25690.REG06.B.IINDPM--;
    RegUpdateSignal |= (1<<Reg06);
}

void BQ25690_IncreaseVINDPM(void)
{
    BQ25690.REG08.B.VINDPM++;
    RegUpdateSignal |= (1<<Reg08);
}

void BQ25690_DecreaseVINDPM(void)
{
    BQ25690.REG08.B.VINDPM--;
    RegUpdateSignal |= (1<<Reg08);
}

void BQ25690_IncreaseICHG(void)
{
    BQ25690.REG02.B.ICHG++;
    //BQ25690.REG1C.B.ICHG_PIN_OVERRIDE = 1;
    RegUpdateSignal |= (1<<Reg02);
    //RegUpdateSignal |= (1<<Reg1C);
}

void BQ25690_DecreaseICHG(void)
{
    BQ25690.REG02.B.ICHG--;
    //BQ25690.REG1C.B.ICHG_PIN_OVERRIDE = 1;
    RegUpdateSignal |= (1<<Reg02);
    //RegUpdateSignal |= (1<<Reg1C);
}

void BQ25690_IncreaseICHGOver(void)
{
    BQ25690.REG1C.B.ICHG_PIN_OVERRIDE = 1;
    RegUpdateSignal |= (1<<Reg1C);
}

void BQ25690_DecreaseICHGOver(void)
{
    BQ25690.REG1C.B.ICHG_PIN_OVERRIDE = 0;
    RegUpdateSignal |= (1<<Reg1C);
}

void BQ25690_EnableCharge(void)
{
    BQ25690.REG13.B.EN_CHG = 1;
    RegUpdateSignal |= (1<<Reg13);
}

void BQ25690_DisableCharge(void)
{
    BQ25690.REG13.B.EN_CHG = 0;
    RegUpdateSignal |= (1<<Reg13);
}

