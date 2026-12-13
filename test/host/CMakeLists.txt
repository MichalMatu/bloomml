cmake_minimum_required(VERSION 3.16)
project(environment_control_host_tests LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

add_executable(
  environment_control_tests
  "${PROJECT_ROOT}/test/test_environment_controller/test_main.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/EnvironmentController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/EnvironmentTypes.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/FeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/ModelRuntime.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/SafetySupervisor.cpp"
)

target_include_directories(
  environment_control_tests
  PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${PROJECT_ROOT}/lib/environment_control/src"
    "${PROJECT_ROOT}/tests/fixtures"
    "${PROJECT_ROOT}/components/emlearn_runtime/include"
)

target_compile_features(environment_control_tests PRIVATE cxx_std_17)
target_compile_options(environment_control_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_v6_tests
  "${PROJECT_ROOT}/test/test_climate_v6/test_main.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
)
target_include_directories(climate_v6_tests PRIVATE "${PROJECT_ROOT}/lib/environment_control/src/climate")
target_compile_features(climate_v6_tests PRIVATE cxx_std_17)
target_compile_options(climate_v6_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_runtime_parity_tests
  "${PROJECT_ROOT}/test/test_climate_runtime_parity/test_main.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
)
target_include_directories(
  climate_runtime_parity_tests
  PRIVATE
    "${PROJECT_ROOT}/lib/environment_control/src/climate"
    "${PROJECT_ROOT}/tests/fixtures"
)
target_compile_features(climate_runtime_parity_tests PRIVATE cxx_std_17)
target_compile_options(climate_runtime_parity_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_control_loop_tests
  "${PROJECT_ROOT}/test/test_climate_control_loop/test_main.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateControlLoop.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
)
target_include_directories(climate_control_loop_tests PRIVATE "${PROJECT_ROOT}/lib/environment_control/src/climate")
target_compile_features(climate_control_loop_tests PRIVATE cxx_std_17)
target_compile_options(climate_control_loop_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_virtual_hil_tests
  "${PROJECT_ROOT}/test/test_climate_virtual_hil/test_main.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateControlLoop.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
)
target_include_directories(climate_virtual_hil_tests PRIVATE "${PROJECT_ROOT}/lib/environment_control/src/climate")
target_compile_features(climate_virtual_hil_tests PRIVATE cxx_std_17)
target_compile_options(climate_virtual_hil_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_io_adapter_tests
  "${PROJECT_ROOT}/test/test_climate_io_adapters/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateIoAdapters.cpp"
)
target_include_directories(
  climate_io_adapter_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(climate_io_adapter_tests PRIVATE cxx_std_17)
target_compile_options(climate_io_adapter_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_application_composition_tests
  "${PROJECT_ROOT}/test/test_climate_application_composition/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateApplication.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateIoAdapters.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateControlLoop.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
)
target_include_directories(
  climate_application_composition_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(climate_application_composition_tests PRIVATE cxx_std_17)
target_compile_options(climate_application_composition_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_deterministic_fake_runtime_tests
  "${PROJECT_ROOT}/test/test_climate_deterministic_fake_runtime/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateApplication.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateIoAdapters.cpp"
  "${PROJECT_ROOT}/src/climate/ClimateDeterministicFake.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateControlLoop.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
)
target_include_directories(
  climate_deterministic_fake_runtime_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(climate_deterministic_fake_runtime_tests PRIVATE cxx_std_17)
target_compile_options(climate_deterministic_fake_runtime_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_diagnostics_tests
  "${PROJECT_ROOT}/test/test_climate_diagnostics/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/ClimateDiagnostics.cpp"
)
target_include_directories(
  climate_diagnostics_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(climate_diagnostics_tests PRIVATE cxx_std_17)
target_compile_options(climate_diagnostics_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_fault_soak_tests
  "${PROJECT_ROOT}/test/test_climate_fault_soak/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateApplication.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateIoAdapters.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateControlLoop.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
)
target_include_directories(
  climate_fault_soak_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(climate_fault_soak_tests PRIVATE cxx_std_17)
target_compile_options(climate_fault_soak_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_composite_input_tests
  "${PROJECT_ROOT}/test/test_climate_composite_input/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateCompositeInput.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateApplication.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateIoAdapters.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateControlLoop.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
)
target_include_directories(
  climate_composite_input_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(climate_composite_input_tests PRIVATE cxx_std_17)
target_compile_options(climate_composite_input_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_execution_contract_tests
  "${PROJECT_ROOT}/test/test_output_execution_contracts/test_main.cpp"
)
target_include_directories(output_execution_contract_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_execution_contract_tests PRIVATE cxx_std_17)
target_compile_options(output_execution_contract_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_intents_tests
  "${PROJECT_ROOT}/test/test_output_intents/test_main.cpp"
)
target_include_directories(output_intents_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_intents_tests PRIVATE cxx_std_17)
target_compile_options(output_intents_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_types_tests
  "${PROJECT_ROOT}/test/test_output_types/test_main.cpp"
)
target_include_directories(
  output_types_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(output_types_tests PRIVATE cxx_std_17)
target_compile_options(output_types_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_supervisor_resolver_tests
  "${PROJECT_ROOT}/test/test_output_supervisor_resolver/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorResolver.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
)
target_include_directories(output_supervisor_resolver_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_supervisor_resolver_tests PRIVATE cxx_std_17)
target_compile_options(output_supervisor_resolver_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_supervisor_executor_tests
  "${PROJECT_ROOT}/test/test_output_supervisor_executor/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorExecutor.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorResolver.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
)
target_include_directories(output_supervisor_executor_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_supervisor_executor_tests PRIVATE cxx_std_17)
target_compile_options(output_supervisor_executor_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_execution_projection_tests
  "${PROJECT_ROOT}/test/test_output_execution_projection/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputExecutionProjection.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
)
target_include_directories(output_execution_projection_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_execution_projection_tests PRIVATE cxx_std_17)
target_compile_options(output_execution_projection_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_output_supervisor_sink_tests
  "${PROJECT_ROOT}/test/test_climate_output_supervisor_sink/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/ClimateOutputSupervisorSink.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputExecutionProjection.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorExecutor.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorResolver.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateSemanticOutput.cpp"
)
target_include_directories(
  climate_output_supervisor_sink_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_sources(climate_output_supervisor_sink_tests PRIVATE
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp")
target_include_directories(climate_output_supervisor_sink_tests PRIVATE
  "${PROJECT_ROOT}/lib/ipo_profile/src")
target_compile_features(climate_output_supervisor_sink_tests PRIVATE cxx_std_17)
target_compile_options(climate_output_supervisor_sink_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_policy_config_tests
  "${PROJECT_ROOT}/test/test_output_policy_config/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
)
target_include_directories(output_policy_config_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_policy_config_tests PRIVATE cxx_std_17)
target_compile_options(output_policy_config_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_execution_telemetry_tests
  "${PROJECT_ROOT}/test/test_output_execution_telemetry/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputExecutionTelemetry.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
)
target_include_directories(output_execution_telemetry_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_execution_telemetry_tests PRIVATE cxx_std_17)
target_compile_options(output_execution_telemetry_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_persistence_schema_tests
  "${PROJECT_ROOT}/test/test_output_persistence_schema/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/persistence/OutputPersistenceSchema.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
)
target_include_directories(output_persistence_schema_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_persistence_schema_tests PRIVATE cxx_std_17)
target_compile_options(output_persistence_schema_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_persistence_coordinator_tests
  "${PROJECT_ROOT}/test/test_output_persistence_coordinator/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/persistence/OutputPersistenceCoordinator.cpp"
  "${PROJECT_ROOT}/src/climate/output/persistence/OutputPersistenceStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/persistence/OutputPersistenceSchema.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputLifecycleExecutor.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
)
target_include_directories(output_persistence_coordinator_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_persistence_coordinator_tests PRIVATE cxx_std_17)
target_compile_options(output_persistence_coordinator_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_persistence_store_tests
  "${PROJECT_ROOT}/test/test_output_persistence_store/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/persistence/OutputPersistenceStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/persistence/OutputPersistenceSchema.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
)
target_include_directories(output_persistence_store_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_persistence_store_tests PRIVATE cxx_std_17)
target_compile_options(output_persistence_store_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_supervisor_lifecycle_tests
  "${PROJECT_ROOT}/test/test_output_supervisor_lifecycle/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
)
target_include_directories(output_supervisor_lifecycle_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_supervisor_lifecycle_tests PRIVATE cxx_std_17)
target_compile_options(output_supervisor_lifecycle_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_lifecycle_executor_tests
  "${PROJECT_ROOT}/test/test_output_lifecycle_executor/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputLifecycleExecutor.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
)
target_include_directories(output_lifecycle_executor_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_lifecycle_executor_tests PRIVATE cxx_std_17)
target_compile_options(output_lifecycle_executor_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_runtime_lifecycle_control_tests
  "${PROJECT_ROOT}/test/test_output_runtime_lifecycle_control/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputRuntimeLifecycleControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputLifecycleExecutor.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorResolver.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
)
target_include_directories(output_runtime_lifecycle_control_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_runtime_lifecycle_control_tests PRIVATE cxx_std_17)
target_compile_options(output_runtime_lifecycle_control_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_automation_control_tests
  "${PROJECT_ROOT}/test/test_output_automation_control/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/control/OutputAutomationControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputLifecycleExecutor.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorResolver.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
)
target_include_directories(output_automation_control_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_automation_control_tests PRIVATE cxx_std_17)
target_compile_options(output_automation_control_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_manual_control_tests
  "${PROJECT_ROOT}/test/test_output_manual_control/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/control/OutputManualControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorResolver.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
  "${PROJECT_ROOT}/src/climate/output/LampSafety.cpp"
)
target_include_directories(output_manual_control_tests PRIVATE "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src")
target_compile_features(output_manual_control_tests PRIVATE cxx_std_17)
target_compile_options(output_manual_control_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  output_maintenance_control_tests
  "${PROJECT_ROOT}/test/test_output_maintenance_control/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/control/OutputMaintenanceControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/control/OutputAutomationControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputLifecycleExecutor.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
)
target_include_directories(output_maintenance_control_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_maintenance_control_tests PRIVATE cxx_std_17)
target_compile_options(output_maintenance_control_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  climate_semantic_output_tests
  "${PROJECT_ROOT}/test/test_climate_semantic_output/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateIoAdapters.cpp"
  "${PROJECT_ROOT}/src/climate/application/ClimateSemanticOutput.cpp"
  "${PROJECT_ROOT}/src/climate/rf433/ClimateRf433EndpointRegistry.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputBindings.cpp"
)
target_include_directories(
  climate_semantic_output_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(climate_semantic_output_tests PRIVATE cxx_std_17)
target_compile_options(climate_semantic_output_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage28d_binary_role_arbiter_tests
  "${PROJECT_ROOT}/test/test_stage28d_binary_role_arbiter/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/compatibility/stage28d/Stage28dBinaryRoleArbiter.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
)
target_include_directories(stage28d_binary_role_arbiter_tests PRIVATE "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src")
target_compile_features(stage28d_binary_role_arbiter_tests PRIVATE cxx_std_17)
target_compile_options(stage28d_binary_role_arbiter_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage28d_rf_output_endpoint_tests
  "${PROJECT_ROOT}/test/test_stage28d_rf_output_endpoint/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/compatibility/stage28d/Stage28dRfOutputEndpoint.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
)
target_include_directories(stage28d_rf_output_endpoint_tests PRIVATE "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src")
target_compile_features(stage28d_rf_output_endpoint_tests PRIVATE cxx_std_17)
target_compile_options(stage28d_rf_output_endpoint_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage28d_lamp_safety_tests
  "${PROJECT_ROOT}/test/test_stage28d_lamp_safety/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/LampSafety.cpp"
)
target_include_directories(
  stage28d_lamp_safety_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(stage28d_lamp_safety_tests PRIVATE cxx_std_17)
target_compile_options(stage28d_lamp_safety_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  europe_warsaw_time_tests
  "${PROJECT_ROOT}/test/test_europe_warsaw_time/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/schedule/EuropeWarsawTime.cpp"
)
target_include_directories(europe_warsaw_time_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(europe_warsaw_time_tests PRIVATE cxx_std_17)
target_compile_options(europe_warsaw_time_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage27_schedule_profile_tests
  "${PROJECT_ROOT}/test/test_stage27_schedule_profile/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/schedule/ScheduleProfile.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/schedule/EuropeWarsawTime.cpp"
)
target_include_directories(
  stage27_schedule_profile_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(stage27_schedule_profile_tests PRIVATE cxx_std_17)
target_compile_options(stage27_schedule_profile_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage27_schedule_intent_tests
  "${PROJECT_ROOT}/test/test_stage27_schedule_intent/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/schedule/ScheduleIntentAdapter.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/schedule/ScheduleProfile.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/schedule/EuropeWarsawTime.cpp"
)
target_include_directories(
  stage27_schedule_intent_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(stage27_schedule_intent_tests PRIVATE cxx_std_17)
target_compile_options(stage27_schedule_intent_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage28d_output_intent_parity_tests
  "${PROJECT_ROOT}/test/test_stage28d_output_intent_parity/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/schedule/ScheduleIntentAdapter.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/schedule/ScheduleProfile.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/schedule/EuropeWarsawTime.cpp"
  "${PROJECT_ROOT}/src/climate/output/LampSafety.cpp"
)
target_include_directories(
  stage28d_output_intent_parity_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(stage28d_output_intent_parity_tests PRIVATE cxx_std_17)
target_compile_options(stage28d_output_intent_parity_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  tp357_decoder_tests
  "${PROJECT_ROOT}/test/test_tp357_decoder/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/Tp357Decoder.cpp"
)
target_include_directories(tp357_decoder_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(tp357_decoder_tests PRIVATE cxx_std_17)
target_compile_options(tp357_decoder_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage27_telemetry_tests
  "${PROJECT_ROOT}/test/test_stage27_telemetry/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/telemetry/Stage27LogFormat.cpp"
)
target_include_directories(stage27_telemetry_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(stage27_telemetry_tests PRIVATE cxx_std_17)
target_compile_options(stage27_telemetry_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  ble_climate_state_tests
  "${PROJECT_ROOT}/test/test_ble_climate_state/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/BleClimateState.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/BthomeV2Decoder.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/Tp357Decoder.cpp"
)
target_include_directories(ble_climate_state_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(ble_climate_state_tests PRIVATE cxx_std_17)
target_compile_options(ble_climate_state_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage27_native_inputs_tests
  "${PROJECT_ROOT}/test/test_stage27_native_inputs/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/BthomeV2Decoder.cpp"
  "${PROJECT_ROOT}/src/climate/input/rtc/Ds3231Codec.cpp"
)
target_include_directories(stage27_native_inputs_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(stage27_native_inputs_tests PRIVATE cxx_std_17)
target_compile_options(stage27_native_inputs_tests PRIVATE -Wall -Wextra -Wpedantic)

# Compile the actual SCD41 source against deterministic host-only driver stubs.
add_executable(scd41_recovery_tests
  "${PROJECT_ROOT}/test/test_scd41_recovery/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/input/sensors/Scd41InsideSource.cpp"
)
target_include_directories(scd41_recovery_tests PRIVATE
  "${PROJECT_ROOT}/test/test_scd41_recovery/stubs"
  "${PROJECT_ROOT}/src"
  "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(scd41_recovery_tests PRIVATE cxx_std_17)
target_compile_options(scd41_recovery_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME scd41_recovery_tests COMMAND scd41_recovery_tests)

add_executable(
  stage27_fault_freshness_tests
  "${PROJECT_ROOT}/test/test_stage27_fault_freshness/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/BleClimateState.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/BthomeV2Decoder.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/Tp357Decoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
  "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
)
target_include_directories(
  stage27_fault_freshness_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src/climate"
)
target_compile_features(stage27_fault_freshness_tests PRIVATE cxx_std_17)
target_compile_options(stage27_fault_freshness_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage27_file_durability_tests
  "${PROJECT_ROOT}/test/test_stage27_file_durability/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/storage/FileDurability.cpp"
)
target_include_directories(stage27_file_durability_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(stage27_file_durability_tests PRIVATE cxx_std_17)
target_compile_options(stage27_file_durability_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  stage28_service_console_tests
  "${PROJECT_ROOT}/test/test_stage28_service_console/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/console/Stage28ServiceConsoleCommand.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/console/Stage28ServiceConsoleRouter.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/console/Stage28ServiceConsoleOutputCommands.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/console/ServiceConsoleTextSink.cpp"
  "${PROJECT_ROOT}/src/climate/output/control/OutputManualControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/control/OutputAutomationControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/control/OutputMaintenanceControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputLifecycleExecutor.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
)
target_include_directories(stage28_service_console_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(stage28_service_console_tests PRIVATE cxx_std_17)
target_compile_options(stage28_service_console_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(
  rf433_protocol_tests
  "${PROJECT_ROOT}/test/test_rf433_protocol/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/rf433/Rf433ProtocolCodec.cpp"
)
target_include_directories(rf433_protocol_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(rf433_protocol_tests PRIVATE cxx_std_17)
target_compile_options(rf433_protocol_tests PRIVATE -Wall -Wextra -Wpedantic)

if(UNIX)
  target_link_libraries(environment_control_tests PRIVATE m)
  target_link_libraries(climate_v6_tests PRIVATE m)
  target_link_libraries(climate_runtime_parity_tests PRIVATE m)
  target_link_libraries(climate_control_loop_tests PRIVATE m)
  target_link_libraries(climate_virtual_hil_tests PRIVATE m)
  target_link_libraries(climate_io_adapter_tests PRIVATE m)
  target_link_libraries(climate_application_composition_tests PRIVATE m)
  target_link_libraries(climate_deterministic_fake_runtime_tests PRIVATE m)
  target_link_libraries(climate_fault_soak_tests PRIVATE m)
  target_link_libraries(climate_diagnostics_tests PRIVATE m)
  target_link_libraries(climate_composite_input_tests PRIVATE m)
  target_link_libraries(climate_semantic_output_tests PRIVATE m)
  target_link_libraries(stage28d_binary_role_arbiter_tests PRIVATE m)
  target_link_libraries(stage28d_rf_output_endpoint_tests PRIVATE m)
  target_link_libraries(stage28d_lamp_safety_tests PRIVATE m)
  target_link_libraries(stage27_telemetry_tests PRIVATE m)
  target_link_libraries(stage27_fault_freshness_tests PRIVATE m)
endif()

enable_testing()
add_test(NAME environment_control_tests COMMAND environment_control_tests)
add_test(NAME climate_v6_tests COMMAND climate_v6_tests)
add_test(NAME climate_runtime_parity_tests COMMAND climate_runtime_parity_tests)
add_test(NAME climate_control_loop_tests COMMAND climate_control_loop_tests)
add_test(NAME climate_virtual_hil_tests COMMAND climate_virtual_hil_tests)
add_test(NAME climate_io_adapter_tests COMMAND climate_io_adapter_tests)
add_test(NAME climate_application_composition_tests COMMAND climate_application_composition_tests)
add_test(NAME climate_deterministic_fake_runtime_tests COMMAND climate_deterministic_fake_runtime_tests)
add_test(NAME climate_fault_soak_tests COMMAND climate_fault_soak_tests)
add_test(NAME climate_diagnostics_tests COMMAND climate_diagnostics_tests)
add_test(NAME climate_composite_input_tests COMMAND climate_composite_input_tests)
add_test(NAME output_execution_contract_tests COMMAND output_execution_contract_tests)
add_test(NAME output_intents_tests COMMAND output_intents_tests)
add_test(NAME output_types_tests COMMAND output_types_tests)
add_test(NAME output_supervisor_resolver_tests COMMAND output_supervisor_resolver_tests)
add_test(NAME output_supervisor_executor_tests COMMAND output_supervisor_executor_tests)
add_test(NAME output_execution_projection_tests COMMAND output_execution_projection_tests)
add_test(NAME output_execution_telemetry_tests COMMAND output_execution_telemetry_tests)
add_test(NAME climate_output_supervisor_sink_tests COMMAND climate_output_supervisor_sink_tests)
add_test(NAME output_policy_config_tests COMMAND output_policy_config_tests)
add_test(NAME output_persistence_schema_tests COMMAND output_persistence_schema_tests)
add_test(NAME output_persistence_coordinator_tests COMMAND output_persistence_coordinator_tests)
add_test(NAME output_persistence_store_tests COMMAND output_persistence_store_tests)
add_test(NAME output_supervisor_lifecycle_tests COMMAND output_supervisor_lifecycle_tests)
add_test(NAME output_lifecycle_executor_tests COMMAND output_lifecycle_executor_tests)
add_test(NAME output_runtime_lifecycle_control_tests COMMAND output_runtime_lifecycle_control_tests)
add_test(NAME output_automation_control_tests COMMAND output_automation_control_tests)
add_test(NAME output_manual_control_tests COMMAND output_manual_control_tests)
add_test(NAME output_maintenance_control_tests COMMAND output_maintenance_control_tests)
add_test(NAME climate_semantic_output_tests COMMAND climate_semantic_output_tests)
add_test(NAME stage28d_binary_role_arbiter_tests COMMAND stage28d_binary_role_arbiter_tests)
add_test(NAME stage28d_rf_output_endpoint_tests COMMAND stage28d_rf_output_endpoint_tests)
add_test(NAME stage28d_lamp_safety_tests COMMAND stage28d_lamp_safety_tests)
add_test(NAME europe_warsaw_time_tests COMMAND europe_warsaw_time_tests)
add_test(NAME stage27_schedule_profile_tests COMMAND stage27_schedule_profile_tests)
add_test(NAME stage27_schedule_intent_tests COMMAND stage27_schedule_intent_tests)
add_test(NAME stage28d_output_intent_parity_tests COMMAND stage28d_output_intent_parity_tests)
add_test(NAME tp357_decoder_tests COMMAND tp357_decoder_tests)
add_test(NAME stage27_telemetry_tests COMMAND stage27_telemetry_tests)
add_test(NAME ble_climate_state_tests COMMAND ble_climate_state_tests)
add_executable(ble_discovery_tests
  "${PROJECT_ROOT}/test/test_ble_discovery/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/BleDiscoveryRegistry.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/Tp357Decoder.cpp"
  "${PROJECT_ROOT}/src/climate/input/ble/BthomeV2Decoder.cpp")
target_include_directories(ble_discovery_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src")
target_compile_features(ble_discovery_tests PRIVATE cxx_std_17)
target_compile_options(ble_discovery_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME ble_discovery_tests COMMAND ble_discovery_tests)
add_test(NAME stage27_native_inputs_tests COMMAND stage27_native_inputs_tests)
add_test(NAME stage27_fault_freshness_tests COMMAND stage27_fault_freshness_tests)
add_test(NAME stage27_file_durability_tests COMMAND stage27_file_durability_tests)
add_test(NAME stage28_service_console_tests COMMAND stage28_service_console_tests)
add_test(NAME rf433_protocol_tests COMMAND rf433_protocol_tests)

add_executable(
  rf433_output_transport_tests
  "${PROJECT_ROOT}/test/test_rf433_output_transport/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/rf433/Rf433OutputTransport.cpp"
  "${PROJECT_ROOT}/src/climate/rf433/ClimateRf433EndpointRegistry.cpp"
)
target_include_directories(
  rf433_output_transport_tests
  PRIVATE
    "${PROJECT_ROOT}/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
)
target_compile_features(rf433_output_transport_tests PRIVATE cxx_std_17)
target_compile_options(rf433_output_transport_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME rf433_output_transport_tests COMMAND rf433_output_transport_tests)

add_executable(
  output_state_store_tests
  "${PROJECT_ROOT}/test/test_output_state_store/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
)
target_include_directories(output_state_store_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(output_state_store_tests PRIVATE cxx_std_17)
target_compile_options(output_state_store_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME output_state_store_tests COMMAND output_state_store_tests)

add_executable(
  binary_actuator_policy_tests
  "${PROJECT_ROOT}/test/test_binary_actuator_policy/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
)
target_include_directories(binary_actuator_policy_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(binary_actuator_policy_tests PRIVATE cxx_std_17)
target_compile_options(binary_actuator_policy_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME binary_actuator_policy_tests COMMAND binary_actuator_policy_tests)


add_executable(
  runtime_cycle_state_tests
  "${PROJECT_ROOT}/test/test_runtime_cycle_state/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/core/RuntimeCycleState.cpp"
)
target_include_directories(runtime_cycle_state_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(runtime_cycle_state_tests PRIVATE cxx_std_17)
target_compile_options(runtime_cycle_state_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME runtime_cycle_state_tests COMMAND runtime_cycle_state_tests)


add_executable(
  service_console_text_sink_tests
  "${PROJECT_ROOT}/test/test_service_console_text_sink/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/console/ServiceConsoleTextSink.cpp"
)
target_include_directories(service_console_text_sink_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(service_console_text_sink_tests PRIVATE cxx_std_17)
target_compile_options(service_console_text_sink_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME service_console_text_sink_tests COMMAND service_console_text_sink_tests)

# Focused, portable IPO v2 contract gate. No ESP-IDF, NVS, RF or hardware I/O.
# Run independently: cmake -S test/host -B build/host-tests &&
#   cmake --build build/host-tests --target ipo_profile_tests &&
#   ctest --test-dir build/host-tests -R '^ipo_profile_tests$' --output-on-failure
add_executable(
  ipo_profile_tests
  "${PROJECT_ROOT}/test/test_ipo_profile/test_main.cpp"
)
target_include_directories(
  ipo_profile_tests
  PRIVATE
    "${PROJECT_ROOT}/lib/ipo_profile/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
    "${PROJECT_ROOT}/src"
)
target_compile_features(ipo_profile_tests PRIVATE cxx_std_17)
target_compile_options(ipo_profile_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME ipo_profile_tests COMMAND ipo_profile_tests)

# Transactional IPO v2 activation host-only fault-injection tests. Uses a
# fake storage/qualification gate and does NOT compile ESP-IDF or RF drivers.
add_executable(ipo_activation_tests
  "${PROJECT_ROOT}/test/test_ipo_activation/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/control/OutputAutomationControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputRuntimeLifecycleControl.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputLifecycleExecutor.cpp"
  "${PROJECT_ROOT}/src/climate/output/lifecycle/OutputSupervisorLifecycle.cpp"
  "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorResolver.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
  "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
)
target_include_directories(ipo_activation_tests PRIVATE
  "${PROJECT_ROOT}/lib/ipo_profile/src"
  "${PROJECT_ROOT}/lib/environment_control/src"
  "${PROJECT_ROOT}/src"
)
target_compile_features(ipo_activation_tests PRIVATE cxx_std_17)
target_compile_options(ipo_activation_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME ipo_activation_tests COMMAND ipo_activation_tests)

# Production NVS journal compiled unchanged against a transactional ESP-IDF
# NVS API double; exercises the actual two-slot/CRC/rollback code, no board.
add_executable(ipo_nvs_journal_tests
  "${PROJECT_ROOT}/test/test_ipo_nvs_journal/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/profile/IpoProfileNvsJournal.cpp"
  "${PROJECT_ROOT}/src/climate/runtime/network/LocalWifiNvsStore.cpp"
)
target_include_directories(ipo_nvs_journal_tests PRIVATE
  "${PROJECT_ROOT}/test/test_ipo_nvs_journal"
  "${PROJECT_ROOT}/lib/ipo_profile/src"
  "${PROJECT_ROOT}/lib/environment_control/src"
  "${PROJECT_ROOT}/src"
)
target_compile_features(ipo_nvs_journal_tests PRIVATE cxx_std_17)
target_compile_options(ipo_nvs_journal_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME ipo_nvs_journal_tests COMMAND ipo_nvs_journal_tests)

# Real firmware JSON decoder, using the existing ESP-IDF cJSON source on host.
# Opt in with -DBLOOMML_CJSON_SOURCE_DIR=<directory containing cJSON.c/h>.
# The normal dependency-free host suite remains usable.
set(BLOOMML_CJSON_SOURCE_DIR "" CACHE PATH "Existing cJSON source directory")
if(BLOOMML_CJSON_SOURCE_DIR)
  if(NOT EXISTS "${BLOOMML_CJSON_SOURCE_DIR}/cJSON.c" OR
     NOT EXISTS "${BLOOMML_CJSON_SOURCE_DIR}/cJSON.h")
    message(FATAL_ERROR "BLOOMML_CJSON_SOURCE_DIR must contain cJSON.c and cJSON.h")
  endif()
  enable_language(C)

  target_sources(output_maintenance_control_tests PRIVATE
    "${PROJECT_ROOT}/src/climate/runtime/admin/SocketApi.cpp"
    "${BLOOMML_CJSON_SOURCE_DIR}/cJSON.c")
  target_include_directories(output_maintenance_control_tests PRIVATE "${BLOOMML_CJSON_SOURCE_DIR}")
  target_compile_definitions(output_maintenance_control_tests PRIVATE BLOOMML_TEST_SOCKET_BRIDGE=1)

  add_executable(native_socket_api_tests
    "${PROJECT_ROOT}/test/test_native_socket_api/test_main.cpp"
    "${PROJECT_ROOT}/src/climate/runtime/admin/SocketApi.cpp"
    "${BLOOMML_CJSON_SOURCE_DIR}/cJSON.c")
  target_include_directories(native_socket_api_tests PRIVATE
    "${PROJECT_ROOT}/src" "${BLOOMML_CJSON_SOURCE_DIR}")
  target_compile_features(native_socket_api_tests PRIVATE cxx_std_17)
  add_test(NAME native_socket_api_tests COMMAND native_socket_api_tests)

  add_executable(shelly_rpc_codec_tests
    "${PROJECT_ROOT}/test/test_shelly_rpc_codec/test_main.cpp"
    "${PROJECT_ROOT}/src/climate/output/transport/ShellyRpcCodec.cpp"
    "${BLOOMML_CJSON_SOURCE_DIR}/cJSON.c")
  target_include_directories(shelly_rpc_codec_tests PRIVATE
    "${PROJECT_ROOT}/src" "${BLOOMML_CJSON_SOURCE_DIR}")
  target_compile_features(shelly_rpc_codec_tests PRIVATE cxx_std_17)
  add_test(NAME shelly_rpc_codec_tests COMMAND shelly_rpc_codec_tests)

  add_executable(shelly_http_readonly_tests
    "${PROJECT_ROOT}/test/test_shelly_http/test_main.cpp"
    "${PROJECT_ROOT}/src/climate/runtime/network/ShellyReadOnlyHttp.cpp"
    "${PROJECT_ROOT}/src/climate/output/transport/ShellyRpcCodec.cpp"
    "${BLOOMML_CJSON_SOURCE_DIR}/cJSON.c")
  target_include_directories(shelly_http_readonly_tests PRIVATE
    "${PROJECT_ROOT}/test/test_shelly_http"
    "${PROJECT_ROOT}/src" "${BLOOMML_CJSON_SOURCE_DIR}")
  target_compile_features(shelly_http_readonly_tests PRIVATE cxx_std_17)
  add_test(NAME shelly_http_readonly_tests COMMAND shelly_http_readonly_tests)
  add_executable(ipo_json_decode_tests
    "${PROJECT_ROOT}/test/test_ipo_json_decode/test_main.cpp"
    "${PROJECT_ROOT}/src/climate/runtime/profile/IpoProfileJsonDecode.cpp"
    "${BLOOMML_CJSON_SOURCE_DIR}/cJSON.c")
  target_include_directories(ipo_json_decode_tests PRIVATE
    "${BLOOMML_CJSON_SOURCE_DIR}"
    "${PROJECT_ROOT}/lib/ipo_profile/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
    "${PROJECT_ROOT}/src")
  target_sources(ipo_json_decode_tests PRIVATE
    "${PROJECT_ROOT}/src/climate/output/LampSafety.cpp"
    "${PROJECT_ROOT}/src/climate/output/OutputExecutionTelemetry.cpp"
    "${PROJECT_ROOT}/test/test_ipo_json_decode/vertical_host.cpp"
    "${PROJECT_ROOT}/src/climate/application/ClimateApplication.cpp"
    "${PROJECT_ROOT}/src/climate/application/ClimateIoAdapters.cpp"
    "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateControlLoop.cpp"
    "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
    "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
    "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
    "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp"
    "${PROJECT_ROOT}/src/climate/output/supervisor/ClimateOutputSupervisorSink.cpp"
    "${PROJECT_ROOT}/src/climate/output/OutputExecutionProjection.cpp"
    "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorExecutor.cpp"
    "${PROJECT_ROOT}/src/climate/output/supervisor/OutputSupervisorResolver.cpp"
    "${PROJECT_ROOT}/src/climate/output/policy/BinaryActuatorPolicy.cpp"
    "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp"
    "${PROJECT_ROOT}/src/climate/application/ClimateSemanticOutput.cpp"
    "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp")
  set(BLOOMML_LAB_STAGE13_DIR "" CACHE PATH "Optional generated Stage13 host weights")
  if(BLOOMML_LAB_STAGE13_DIR)
    if(NOT EXISTS "${BLOOMML_LAB_STAGE13_DIR}/Stage13Weights.h")
      message(FATAL_ERROR "Generate Stage13Weights.h before enabling Stage13 host tests")
    endif()
    target_include_directories(ipo_json_decode_tests PRIVATE "${BLOOMML_LAB_STAGE13_DIR}")
    target_compile_definitions(ipo_json_decode_tests PRIVATE BLOOMML_LAB_STAGE13=1)
    add_executable(stage13_inference_tests
      "${PROJECT_ROOT}/test/lab/stage13_inference_test.cpp"
      "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateRuntimeController.cpp"
      "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateFeatureEncoder.cpp"
      "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
      "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimateTrendEstimator.cpp")
    target_include_directories(stage13_inference_tests PRIVATE
      "${PROJECT_ROOT}/lib/environment_control/src"
      "${BLOOMML_LAB_STAGE13_DIR}")
    target_compile_features(stage13_inference_tests PRIVATE cxx_std_17)
    target_compile_options(stage13_inference_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME stage13_inference_tests COMMAND stage13_inference_tests)

  endif()
  target_compile_features(ipo_json_decode_tests PRIVATE cxx_std_17)
  add_test(NAME ipo_json_decode_tests COMMAND ipo_json_decode_tests
    "${PROJECT_ROOT}/profiles/crowpanel-ipo.v2.json")
  # Cross-boundary product preparation: real parser, C2, transaction and journal.
  # The existing host NVS C API double is the only persistence substitution.
  add_executable(ipo_product_integration_tests
    "${PROJECT_ROOT}/test/test_ipo_nvs_journal/test_main.cpp"
    "${PROJECT_ROOT}/src/climate/runtime/profile/IpoProfileNvsJournal.cpp"
    "${PROJECT_ROOT}/src/climate/runtime/profile/IpoProfileJsonDecode.cpp"
    "${PROJECT_ROOT}/src/climate/runtime/network/LocalWifiNvsStore.cpp"
    "${BLOOMML_CJSON_SOURCE_DIR}/cJSON.c")
  target_include_directories(ipo_product_integration_tests PRIVATE
    "${PROJECT_ROOT}/test/test_ipo_nvs_journal"
    "${PROJECT_ROOT}/lib/ipo_profile/src"
    "${PROJECT_ROOT}/lib/environment_control/src"
    "${PROJECT_ROOT}/src" "${BLOOMML_CJSON_SOURCE_DIR}")
  target_sources(ipo_product_integration_tests PRIVATE
    "${PROJECT_ROOT}/lib/environment_control/src/climate/ClimatePolicy.cpp"
    "${PROJECT_ROOT}/src/climate/application/ClimateSemanticOutput.cpp"
    "${PROJECT_ROOT}/src/climate/output/policy/OutputPolicyConfig.cpp")
  target_compile_definitions(ipo_product_integration_tests PRIVATE BLOOMML_P1_PRODUCT_INTEGRATION=1)
  target_compile_features(ipo_product_integration_tests PRIVATE cxx_std_17)
  add_test(NAME ipo_product_integration_tests COMMAND ipo_product_integration_tests
    "${PROJECT_ROOT}/profiles/crowpanel-ipo.v2.json")
endif()

# Host-only Shelly binding/readback contract. No network or physical writes.
add_executable(shelly_channel_contract_tests
  "${PROJECT_ROOT}/test/test_shelly_channel_contract/test_main.cpp"
  "${PROJECT_ROOT}/test/test_shelly_channel_contract/rpc_transaction.cpp"
  "${PROJECT_ROOT}/test/test_shelly_channel_contract/maintenance_adapter.cpp"
  "${PROJECT_ROOT}/test/test_shelly_channel_contract/readonly_mailbox.cpp"
  "${PROJECT_ROOT}/test/test_shelly_channel_contract/wifi_config.cpp"
  "${PROJECT_ROOT}/test/test_shelly_channel_contract/wifi_provisioning.cpp"
  "${PROJECT_ROOT}/test/test_shelly_channel_contract/wifi_private_ingress.cpp"
  "${PROJECT_ROOT}/test/test_shelly_channel_contract/readonly_probe.cpp")
target_include_directories(shelly_channel_contract_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(shelly_channel_contract_tests PRIVATE cxx_std_17)
target_compile_options(shelly_channel_contract_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME shelly_channel_contract_tests COMMAND shelly_channel_contract_tests)

# Read-only native admin observer, independent of network and hardware.
find_package(Threads REQUIRED)
add_executable(native_admin_cycle_tests
  "${PROJECT_ROOT}/test/test_native_admin_cycle/test_main.cpp")
target_include_directories(native_admin_cycle_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src"
  "${PROJECT_ROOT}/lib/ipo_profile/src")
target_compile_features(native_admin_cycle_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_cycle_tests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(native_admin_cycle_tests PRIVATE Threads::Threads)
add_test(NAME native_admin_cycle_tests COMMAND native_admin_cycle_tests)

add_executable(native_admin_output_history_tests
  "${PROJECT_ROOT}/test/test_native_admin_output_history/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/output/OutputStateStore.cpp")
target_include_directories(native_admin_output_history_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src")
target_compile_features(native_admin_output_history_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_output_history_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_output_history_tests COMMAND native_admin_output_history_tests)

add_executable(native_admin_health_tests
  "${PROJECT_ROOT}/test/test_native_admin_health/test_main.cpp")
target_include_directories(native_admin_health_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src"
  "${PROJECT_ROOT}/lib/ipo_profile/src")
target_compile_features(native_admin_health_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_health_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_health_tests COMMAND native_admin_health_tests)

add_executable(native_admin_json_writer_tests
  "${PROJECT_ROOT}/test/test_native_admin_json_writer/test_main.cpp")
target_include_directories(native_admin_json_writer_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src")
target_compile_features(native_admin_json_writer_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_json_writer_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_json_writer_tests COMMAND native_admin_json_writer_tests)

add_executable(native_admin_cycle_json_tests
  "${PROJECT_ROOT}/test/test_native_admin_cycle_json/test_main.cpp")
target_include_directories(native_admin_cycle_json_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src"
  "${PROJECT_ROOT}/lib/ipo_profile/src")
target_compile_features(native_admin_cycle_json_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_cycle_json_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_cycle_json_tests COMMAND native_admin_cycle_json_tests)

add_executable(native_admin_status_json_tests
  "${PROJECT_ROOT}/test/test_native_admin_status_json/test_main.cpp")
target_include_directories(native_admin_status_json_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src"
  "${PROJECT_ROOT}/lib/ipo_profile/src")
target_compile_features(native_admin_status_json_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_status_json_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_status_json_tests COMMAND native_admin_status_json_tests)

add_executable(native_admin_server_lifecycle_tests
  "${PROJECT_ROOT}/test/test_native_admin_server_lifecycle/test_main.cpp")
target_include_directories(native_admin_server_lifecycle_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(native_admin_server_lifecycle_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_server_lifecycle_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_server_lifecycle_tests COMMAND native_admin_server_lifecycle_tests)

add_executable(wifi_readiness_state_tests
  "${PROJECT_ROOT}/test/test_wifi_readiness_state/test_main.cpp")
target_include_directories(wifi_readiness_state_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(wifi_readiness_state_tests PRIVATE cxx_std_17)
target_compile_options(wifi_readiness_state_tests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(wifi_readiness_state_tests PRIVATE Threads::Threads)
add_test(NAME wifi_readiness_state_tests COMMAND wifi_readiness_state_tests)

add_executable(local_wifi_restore_tests
  "${PROJECT_ROOT}/test/test_local_wifi_restore/test_main.cpp")
target_include_directories(local_wifi_restore_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(local_wifi_restore_tests PRIVATE cxx_std_17)
target_compile_options(local_wifi_restore_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME local_wifi_restore_tests COMMAND local_wifi_restore_tests)

add_executable(native_admin_health_request_gate_tests
  "${PROJECT_ROOT}/test/test_native_admin_health_request_gate/test_main.cpp")
target_include_directories(native_admin_health_request_gate_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(native_admin_health_request_gate_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_health_request_gate_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_health_request_gate_tests COMMAND native_admin_health_request_gate_tests)

add_executable(native_admin_server_owner_tests
  "${PROJECT_ROOT}/test/test_native_admin_server_owner/test_main.cpp")
target_include_directories(native_admin_server_owner_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(native_admin_server_owner_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_server_owner_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_server_owner_tests COMMAND native_admin_server_owner_tests)

add_executable(native_admin_status_read_tests
  "${PROJECT_ROOT}/test/test_native_admin_status_read/test_main.cpp")
target_include_directories(native_admin_status_read_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src"
  "${PROJECT_ROOT}/lib/ipo_profile/src")
target_compile_features(native_admin_status_read_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_status_read_tests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(native_admin_status_read_tests PRIVATE Threads::Threads)
add_test(NAME native_admin_status_read_tests COMMAND native_admin_status_read_tests)

add_executable(native_admin_clock_trust_tests
  "${PROJECT_ROOT}/test/test_native_admin_clock_trust/test_main.cpp")
target_include_directories(native_admin_clock_trust_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src")
target_compile_features(native_admin_clock_trust_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_clock_trust_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_clock_trust_tests COMMAND native_admin_clock_trust_tests)

add_executable(network_clock_sample_tests
  "${PROJECT_ROOT}/test/test_network_clock_sample/test_main.cpp")
target_include_directories(network_clock_sample_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(network_clock_sample_tests PRIVATE cxx_std_17)
target_compile_options(network_clock_sample_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME network_clock_sample_tests COMMAND network_clock_sample_tests)

add_executable(ds3231_recovery_tests
  "${PROJECT_ROOT}/test/test_ds3231_recovery/test_main.cpp"
  "${PROJECT_ROOT}/src/climate/input/rtc/Ds3231ClockSource.cpp"
  "${PROJECT_ROOT}/src/climate/input/rtc/Ds3231Codec.cpp")
target_include_directories(ds3231_recovery_tests PRIVATE
  "${PROJECT_ROOT}/test/test_ds3231_recovery/stubs"
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src")
target_compile_features(ds3231_recovery_tests PRIVATE cxx_std_17)
target_compile_options(ds3231_recovery_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME ds3231_recovery_tests COMMAND ds3231_recovery_tests)

add_executable(native_admin_clock_evidence_tests
  "${PROJECT_ROOT}/test/test_native_admin_clock_evidence/test_main.cpp")
target_include_directories(native_admin_clock_evidence_tests PRIVATE
  "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/environment_control/src"
  "${PROJECT_ROOT}/lib/ipo_profile/src")
target_compile_features(native_admin_clock_evidence_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_clock_evidence_tests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(native_admin_clock_evidence_tests PRIVATE Threads::Threads)
add_test(NAME native_admin_clock_evidence_tests COMMAND native_admin_clock_evidence_tests)

add_executable(shelly_diagnostic_pass_tests
  "${PROJECT_ROOT}/test/test_shelly_diagnostic_pass/test_main.cpp")
target_include_directories(shelly_diagnostic_pass_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(shelly_diagnostic_pass_tests PRIVATE cxx_std_17)
target_compile_options(shelly_diagnostic_pass_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME shelly_diagnostic_pass_tests COMMAND shelly_diagnostic_pass_tests)

add_executable(native_admin_local_login_tests
  "${PROJECT_ROOT}/test/test_native_admin_local_login/test_main.cpp")
target_include_directories(native_admin_local_login_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(native_admin_local_login_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_local_login_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_admin_local_login_tests COMMAND native_admin_local_login_tests)

# Optional native SDK crypto regression. The supplied archive must be built
# for the host, not the ESP32-S3. Default portable tests stay independent.
set(BLOOMML_HOST_MBEDTLS_INCLUDE "" CACHE PATH "Host mbedTLS include directory")
set(BLOOMML_HOST_MBEDCRYPTO_LIBRARY "" CACHE FILEPATH "Host mbedcrypto archive")
if(BLOOMML_HOST_MBEDTLS_INCLUDE OR BLOOMML_HOST_MBEDCRYPTO_LIBRARY)
  if(NOT EXISTS "${BLOOMML_HOST_MBEDTLS_INCLUDE}/mbedtls/pkcs5.h"
      OR NOT EXISTS "${BLOOMML_HOST_MBEDCRYPTO_LIBRARY}")
    message(FATAL_ERROR "Host mbedTLS regression requires both include directory and archive")
  endif()
  add_executable(native_admin_local_password_tests
    "${PROJECT_ROOT}/test/test_native_admin_local_password/test_main.cpp"
    "${PROJECT_ROOT}/src/climate/runtime/admin/LocalPasswordVerifier.cpp"
    "${PROJECT_ROOT}/src/climate/runtime/admin/LocalSessionCrypto.cpp")
  target_include_directories(native_admin_local_password_tests PRIVATE
    "${PROJECT_ROOT}/src" "${PROJECT_ROOT}/lib/ipo_profile/src"
    "${PROJECT_ROOT}/lib/environment_control/src" "${BLOOMML_HOST_MBEDTLS_INCLUDE}")
  target_compile_features(native_admin_local_password_tests PRIVATE cxx_std_17)
  target_compile_options(native_admin_local_password_tests PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)
  target_link_libraries(native_admin_local_password_tests PRIVATE "${BLOOMML_HOST_MBEDCRYPTO_LIBRARY}")
  add_test(NAME native_admin_local_password_tests COMMAND native_admin_local_password_tests)
endif()

add_executable(native_admin_local_session_tests
  "${PROJECT_ROOT}/test/test_native_admin_local_session/test_main.cpp")
target_include_directories(native_admin_local_session_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(native_admin_local_session_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_local_session_tests PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)
add_test(NAME native_admin_local_session_tests COMMAND native_admin_local_session_tests)

add_executable(native_admin_protected_routes_tests
  "${PROJECT_ROOT}/test/test_native_admin_protected_routes/test_main.cpp")
target_include_directories(native_admin_protected_routes_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(native_admin_protected_routes_tests PRIVATE cxx_std_17)
target_compile_options(native_admin_protected_routes_tests PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)
add_test(NAME native_admin_protected_routes_tests COMMAND native_admin_protected_routes_tests)

add_executable(native_private_material_tests
  "${PROJECT_ROOT}/test/test_native_private_material/test_main.cpp")
target_include_directories(native_private_material_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(native_private_material_tests PRIVATE cxx_std_17)
target_compile_options(native_private_material_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME native_private_material_tests COMMAND native_private_material_tests)

add_executable(complete_log_tail_tests
  "${PROJECT_ROOT}/test/test_complete_log_tail/test_main.cpp")
target_include_directories(complete_log_tail_tests PRIVATE "${PROJECT_ROOT}/src")
target_compile_features(complete_log_tail_tests PRIVATE cxx_std_17)
target_compile_options(complete_log_tail_tests PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)
add_test(NAME complete_log_tail_tests COMMAND complete_log_tail_tests)
