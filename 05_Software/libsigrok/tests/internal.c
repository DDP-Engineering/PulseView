#include <config.h>
#include <stdlib.h>
#include <check.h>
#include "internal.h"

int main(void)
{
	SRunner *srunner;
	int ret;

	srunner = srunner_create(suite_create("internal"));
	srunner_add_suite(srunner, suite_hantek_dso3062l_proto());
	srunner_add_suite(srunner, suite_hantek_dso3062l_configure());
	srunner_add_suite(srunner, suite_hantek_dso3062l_capture());
	srunner_add_suite(srunner, suite_hantek_dso3062l_api());
	srunner_add_suite(srunner, suite_hantek_dso3062l_session());
	srunner_add_suite(srunner, suite_atk_dl16_proto());
	srunner_add_suite(srunner, suite_atk_dl16_capture());
	srunner_add_suite(srunner, suite_atk_dl16_api());
	srunner_add_suite(srunner, suite_core_internal());
	srunner_add_suite(srunner, suite_meter_parsers());

	srunner_run_all(srunner, CK_VERBOSE);
	ret = srunner_ntests_failed(srunner);
	srunner_free(srunner);

	return (ret == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
