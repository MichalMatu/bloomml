#pragma once
#include <stdint.h>
void scd4x_init(uint8_t address);
int16_t scd4x_wake_up();
int16_t scd4x_stop_periodic_measurement();
int16_t scd4x_reinit();
int16_t scd4x_start_periodic_measurement();
int16_t scd4x_get_data_ready_status(bool* ready);
int16_t scd4x_read_measurement(uint16_t* co2, int32_t* temperature_mdeg,
                               int32_t* humidity_mpercent);
