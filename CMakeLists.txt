cmake_minimum_required(VERSION 3.13.1)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(app LANGUAGES C)

# Keep exactly one line active
target_sources(app PRIVATE src/mutex.c src/lcd_i2c.c)
# target_sources(app PRIVATE src/binary_semaphore.c src/lcd_i2c.c)
# target_sources(app PRIVATE src/counting_semaphore.c src/lcd_i2c.c)
