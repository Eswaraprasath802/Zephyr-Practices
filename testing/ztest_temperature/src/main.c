#include <zephyr/ztest.h>

/* Function we want to test */
int celsius_to_fahrenheit(int celsius)
{
    return (celsius * 9 / 5) + 32;
}

/* Test case */
ZTEST(temperature_suite, test_freezing_point)
{
    zassert_equal(celsius_to_fahrenheit(0), 32,
                  "0 Celsius should be 32 Fahrenheit");
}

ZTEST(temperature_suite, test_room_temperature)
{
    zassert_equal(celsius_to_fahrenheit(25), 77,
                  "25 Celsius should be 77 Fahrenheit");
}

ZTEST(temperature_suite, test_boiling_point)
{
    zassert_equal(celsius_to_fahrenheit(100), 212,
                  "100 Celsius should be 212 Fahrenheit");
}

/* Register the test suite */
ZTEST_SUITE(temperature_suite, NULL, NULL, NULL, NULL, NULL);