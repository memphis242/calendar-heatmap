/**
 * @file main.c
 * @brief Top-level superloop file that manages the RandomRow software behavior.
 *
 * @author Abdulla Almosalami (memphis242)
 * @date June 3, 2025
 * @copyright MIT License
 */

/* File Inclusions */
#include <cstdint>
#include <limits>
#include <cassert>

// Project-Wide Config
#include "main_config.h"

// HAL
#include "hal.hpp"

// Middleware
#include "inputdriver.hpp"
#include "outputdriver.hpp"
#include "nvm.hpp"

// Internal Software Modules
#include "datetime.hpp"
#include "display.hpp"
#include "diagnostics.hpp"

/* Local Macro Definitions */
constexpr std::uint8_t MAX_INIT_ATTEMPTS = std::numeric_limits<std::uint8_t>::max();

// Constant-like macros

// Function-like macros

/* Local Datatypes */
enum class MainFSM
{
   Init,
   SetTodaysDate,
   UpdateDate,
   SaveToNVM,
   CorrectDates_Search,
   CorrectDates_UpdateDate,
   ScrollDates,
   Idle,
   Sleep,
   SevereFault
};

/* Local Data */

/* Private Function Prototypes */

/* Main Logic */
int main(void)
{

   /* Initialization */

   // Base Hardware
   HAL::PowerModes::Set( HAL::PowerModes::NormalRuntime /* TODO */ );
   HAL::Clock fcpu(1'000'000);
   HAL::RTC rtc();
   HAL::SPI spi_nvm( // FYI: "nvm" == "non-volatile memory" (i.e., EEPROM, FRAM, FEE, ...)
               HAL::SPI::Ports::SPI1,
               100'000, // SCK rate
               HAL::GPIO( // CS
                     HAL::GPIO::Direction::Out,
                     HAL::GPIO::Ports::D1
                     /* TODO */
                  ),
               /* TODO */
            );
   HAL::Timer sleepTmr( // TODO: Figure out how this can be associated automatically with a hardware timer interrupt...
         HAL::Timer::Units::ms,
         std::numeric_limits<std::uint16_t>::max()
      );

   // Middleware
   Middleware::RNG rng(Middleware::RNG::TRNG);
   Middleware::OutputDriver::Init(/* TODO */);
   Middleware::NVM nvm(spi_nvm);
   nvm.reload(); // Read from NVM into RAM
   // TODO: Figure out how to associate RAM vars to NVM segments for various features

   // External Devices
   Devices::Button enterButton(
         Middleware::InputDriver(
               Middleware::InputDriver::Types::Digital,
               HAL::GPIO(
                     HAL::GPIO::Direction::In,
                     HAL::GPIO::Ports::A5
                     /* TODO */
                  )
               ),
         200 // ms, debounce time
      );

   Devices::Display heatmapDisplay(
         nvm
         /* TODO */
      );

   DateTime datetime(rtc);
   Devices::Display dateDisplay(
         datetime
         /* TODO */
      );

   Devices::Knob scrollKnob(
         Middleware::InputDriver(
               Middleware::InputDriver::Types::Analog,
               HAL::ADC(
                     HAL::ADC::Ports::ADC1
                     /* TODO */
                  )
            )
      );

   // Internal Software Modules
   Diagnostics diagnostics();

   /* Local Persistent Data */
   MainFSM MainState = MainFSM::Init;

   /* Local Auto-Data */
   /* (basically persistent though, because we'll be in the while(1) inf loop) */

   /* Core Logic */

   /*
    * enum class MainFSM
    * {
    *    Init,
    *    SetTodaysDate,
    *    UpdateDate,
    *    SaveToNVM,
    *    CorrectDates_Search,
    *    CorrectDates_UpdateDate,
    *    ScrollDates,
    *    Idle,
    *    Sleep,
    *    SevereFault
    * };
    */

   while(1)
   {

      diagnostics.check();
      if ( diagnostics.severeFaultPresent() )
         MainState = MainFSM::SevereFault;

      // Calling .hasBeenPressed() will reset the associated flag within the
      // Button object. This is an intentional design pattern that better suits
      // the superloop design.
      // So, to properly use this, the return value is stored and used as needed.
      bool button_pressed = enterButton.hasBeenPressed();

      switch(MainState)
      {
         /*********************************************************************/
         case MainFSM::Init:

            // TODO
            MainState = MainFSM::Idle;

            break;

         /*********************************************************************/
         case MainFSM::Sleep:

            sleepTmr.reset();
            if ( HAL::PowerModes::WakeUpActive() )
            {
               MainFSM = MainFSM::Idle;
            }
            else
            {
               // The idea right now here is Sleep() puts the MCU to sleep for a
               // few seconds, let it wake itself up, execute an iteration of
               // the main loop, and end up back here again if no wakeup is
               // active.
               HAL::PowerModes::Sleep(SLEEP_CYCLE_TIME);
            }

            break;

         /*********************************************************************/
         case MainFSM::SevereFault:

            dateDisplay.display("ERR"); // NOTE: This will also fail if the fault is in the display drive

            if ( !diagnostics.severeFaultPresent() )
               MainFSM = MainFSM::Idle;
            
            break;

         /*********************************************************************/
         case MainFSM::Idle:
            // Fallthrough
         default:

            auto dur = duration(enterButton.held()); /* FIXME */
            // FIXME: Resetting of sleep timer...

            if ( !enterButton.held() && button_pressed )
               MainState = MainFSM::UpdateDate;

            else if ( dur >= TWO_SECONDS && dur < TEN_SECONDS )
               MainState = MainFSM::ScrollDates;

            else if ( dur >= TEN_SECONDS )
               MainState = MainFSM::CorrectDates_Search;

            else if ( sleepTmr.hasTimeElapsed(GO_TO_SLEEP_WAIT_TIME, HAL::Timer::Units::ms) )
                  MainFSM = Sleep;

            break;
      }

#ifdef DESKTOP_ENV
      // TODO: Exit while(1) infinite loop
#endif
   }

   return 0;
}
