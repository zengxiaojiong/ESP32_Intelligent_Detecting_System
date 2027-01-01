set(src_dirs
            ST7735S
            DHT11
            ADC
            PHOTOSENSOR
            NTC)

set(include_dirs
            ST7735S
            DHT11
            ADC
            PHOTOSENSOR
            NTC)

set(requires
            driver
            esp_timer
            esp_adc)

idf_component_register(SRC_DIRS ${src_dirs} INCLUDE_DIRS ${include_dirs} REQUIRES ${requires})

component_compile_options(-ffast-math -O3 -Wno-error=format=-Wno-format)
