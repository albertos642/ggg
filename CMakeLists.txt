# @file CMakeLists.txt
# @brief ESP-IDF Component Definition for GGG Framework.
#
# @author Alberto Soncini <alberto@synergon-lab.xyz>
# @copyright Copyright (c) 2012-2026 Alberto Soncini.
# @license GPL-3.0-or-later

idf_component_register(
    INCLUDE_DIRS 
        "include" 
        "lib/system_bus/include" 
        "lib/hal_ram_storage/include" 
        "plugins/button/include"
        "plugins/spi_flash_storage/include"
        "plugins/gpio_led/include"
        "plugins/ws2812_led/include"
        "plugins/servo_mg90s/include"
        "plugins/sd_storage/include"
    SRCS 
        "lib/system_bus/src/SystemBus.cpp" 
        "lib/hal_ram_storage/src/RamStorage.cpp"
        "plugins/button/src/ButtonPlugin.cpp"
        "plugins/gpio_led/src/GpioLedPlugin.cpp"
        "plugins/ws2812_led/src/Ws2812LedPlugin.cpp"
        "plugins/servo_mg90s/src/ServoMg90sPlugin.cpp"
        "plugins/sd_storage/src/SdStorage.cpp"
    REQUIRES 
        freertos 
        driver 
        esp_timer 
        esp_hw_support
        fatfs
        sdmmc
)
