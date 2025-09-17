/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * File Name          : freertos.c
 * Description        : Code for freertos applications
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2025 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"
#include "usart.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>
#include <string.h>
#include <rcl/rcl.h>
#include <rcl/error_handling.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <uxr/client/transport.h>
#include <rmw_microxrcedds_c/config.h>
#include <rmw_microros/rmw_microros.h>
#include <trajectory_msgs/msg/joint_trajectory.h>
#include <std_msgs/msg/float64_multi_array.h>
#include <std_msgs/msg/int32.h>
#include <std_msgs/msg/string.h>
#include <rosidl_runtime_c/string_functions.h>
#include <rosidl_runtime_c/primitives_sequence_functions.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
typedef StaticTask_t osStaticThreadDef_t;
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
bool cubemx_transport_open(struct uxrCustomTransport * transport);
bool cubemx_transport_close(struct uxrCustomTransport * transport);
size_t cubemx_transport_write(struct uxrCustomTransport* transport, const uint8_t * buf, size_t len, uint8_t * err);
size_t cubemx_transport_read(struct uxrCustomTransport* transport, uint8_t* buf, size_t len, int timeout, uint8_t* err);

void * microros_allocate(size_t size, void * state);
void microros_deallocate(void * pointer, void * state);
void * microros_reallocate(void * pointer, size_t size, void * state);
void * microros_zero_allocate(size_t number_of_elements, size_t size_of_element, void * state);
/* USER CODE END 4 */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
uint32_t defaultTaskBuffer[3000];
osStaticThreadDef_t defaultTaskControlBlock;
const osThreadAttr_t defaultTask_attributes = {
    .name = "defaultTask",
    .cb_mem = &defaultTaskControlBlock,
    .cb_size = sizeof(defaultTaskControlBlock),
    .stack_mem = &defaultTaskBuffer[0],
    .stack_size = sizeof(defaultTaskBuffer),
    .priority = (osPriority_t)osPriorityNormal,
};

osThreadId_t executeTrajectoryHandle;
uint32_t executeTrajectoryBuffer[3000];
osStaticThreadDef_t executeTrajectoryControlBlock;
const osThreadAttr_t executeTrajectory_attributes = {
    .name = "executeTrajectory",
    .cb_mem = &executeTrajectoryControlBlock,
    .cb_size = sizeof(executeTrajectoryControlBlock),
    .stack_mem = &executeTrajectoryBuffer[0],
    .stack_size = sizeof(executeTrajectoryBuffer),
    .priority = (osPriority_t)osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);
void executeTrajectoryTask(void *argument);
void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
 * @brief  FreeRTOS initialization
 * @param  None
 * @retval None
 */
void MX_FREERTOS_Init(void)
{
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  executeTrajectoryHandle = osThreadNew(executeTrajectoryTask, NULL, &executeTrajectory_attributes);
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */
}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
 * @brief  Function implementing the defaultTask thread.
 * @param  argument: Not used
 * @retval None
 */
/* USER CODE END Header_StartDefaultTask */
//rcl_subscription_t plannedTrajectory;
#define joint_number 6
bool trajectoryStatus = false;
rcl_subscription_t subscriber;
rcl_publisher_t publisher;
rcl_publisher_t publisher_trajectory;

std_msgs__msg__Int32 msg_out;   // Storage for publishing
std_msgs__msg__Int32 msg_in;    // Storage for subscription
std_msgs__msg__Float64MultiArray msg;
std_msgs__msg__Float64MultiArray buffered_trajectory;

std_msgs__msg__String debugger_trajectory;

unsigned int num_handles = 2;

typedef struct{
	double robotarm_joint_0;
	double robotarm_joint_1;
	double robotarm_joint_2;
	double robotarm_joint_3;
	double robotarm_joint_4;
	double robotarm_joint_5;
} jointState;

void processTrajectory(std_msgs__msg__Float64MultiArray *trajectory) {
    rcl_ret_t ret;
    char buffer[200];

    // Check if the trajectory has any data
    if (trajectory->data.size > 0) {
        // Correct loop condition and structure
        for (size_t j = 0; j < trajectory->data.size  / 5; j++) {

            // Declare and initialize the ROS string message
            std_msgs__msg__String debugger_trajectory;
            rosidl_runtime_c__String__init(&debugger_trajectory.data);

            // Use a temporary buffer for snprintf
            snprintf(buffer, sizeof(buffer),
                     "Step: %d\n"
                     "joint_0 %.2f\n"
                     "joint_1 %.2f\n"
                     "joint_2 %.2f\n"
                     "joint_3 %.2f\n"
                     "joint_4 %.2f\n"
                   ,
                     j,
                     trajectory->data.data[5 * j],
                     trajectory->data.data[5 * j + 1],
                     trajectory->data.data[5 * j + 2],
                     trajectory->data.data[5 * j + 3],
                     trajectory->data.data[5 * j + 4]
                    );

            // Assign the C string to the ROS 2 string message
            rosidl_runtime_c__String__assign(&debugger_trajectory.data, buffer);

            // Publish the message
            ret = rcl_publish(&publisher_trajectory, &debugger_trajectory, NULL);
            if (ret != RCL_RET_OK) {
                HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
            }

            // Finalize the ROS 2 string message
            rosidl_runtime_c__String__fini(&debugger_trajectory.data);
        }
    }
}

void trajectory_callback(const void * msgin)
{
    // Cast incoming message
	const std_msgs__msg__Float64MultiArray * msg_received = ( std_msgs__msg__Float64MultiArray *)msgin;
	std_msgs__msg__Float64MultiArray__copy(msg_received, &buffered_trajectory);
	trajectoryStatus = true;
	// Publish the trajectory
	processTrajectory(&buffered_trajectory);

}


void StartDefaultTask(void *argument)
{
    // --- micro-ROS transport setup ---
    rmw_uros_set_custom_transport(
        true,
        (void *)&huart2,
        cubemx_transport_open,
        cubemx_transport_close,
        cubemx_transport_write,
        cubemx_transport_read);


    // --- Allocator ---
    rcl_allocator_t freeRTOS_allocator = rcutils_get_zero_initialized_allocator();
    freeRTOS_allocator.allocate = microros_allocate;
    freeRTOS_allocator.deallocate = microros_deallocate;
    freeRTOS_allocator.reallocate = microros_reallocate;
    freeRTOS_allocator.zero_allocate = microros_zero_allocate;

    if (!rcutils_set_default_allocator(&freeRTOS_allocator)) {
//    	  HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
    	  printf("Allocator failed!\n");
    }

    rcl_allocator_t allocator;
    rclc_support_t support;
    rcl_node_t node;

    allocator = rcl_get_default_allocator();
    // --- Initialize support ---
    rclc_support_init(&support, 0, NULL, &allocator);
    // --- Create node ---

    rclc_node_init_default(&node, "stm32_sub_pub_node", "", &support);
    // --- Initialize messages ---

    // --- Publisher ---
    const rosidl_message_type_support_t * type_support_string_pub =
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Float64MultiArray);

    const rosidl_message_type_support_t * type_support_string_sub =
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Float64MultiArray);

    const rosidl_message_type_support_t * type_support_trajectory_pub =
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String);
    //
    rclc_publisher_init_default(
        &publisher,
        &node,
		type_support_string_pub,
        "test_microros");

    // Trajectory Debugger
    rclc_publisher_init_default(
        &publisher_trajectory,
        &node,
		type_support_trajectory_pub,
        "executing_trajectory");

     // Important allocate memory for the incoming message otherwise callback would not be triggered
     rosidl_runtime_c__double__Sequence__init(&msg.data, 300); // allocates memory for 300 doubles
     msg.layout.dim.size = 1;
     msg.layout.dim.data[0].size = 300;     // 12 elements in that dimension
     msg.layout.data_offset = 0;           // start at the beginning


     std_msgs__msg__Float64MultiArray__init(&buffered_trajectory);

//
//     rosidl_runtime_c__double__Sequence__init(&buffered_trajectory.data, 300); // allocates memory for 300 doubles
//     buffered_trajectory.layout.dim.size = 1;
//     buffered_trajectory.layout.dim.data[0].size = 300;     // 12 elements in that dimension
//     buffered_trajectory.layout.data_offset = 0;           // start at the beginning

     // Set QOS acccording to ROS Agent Topic
     rmw_qos_profile_t custom_qos = rmw_qos_profile_default;
     custom_qos.reliability = RMW_QOS_POLICY_RELIABILITY_RELIABLE;
     custom_qos.durability = RMW_QOS_POLICY_DURABILITY_VOLATILE;
     custom_qos.history = RMW_QOS_POLICY_HISTORY_KEEP_LAST;
     custom_qos.depth = 10;

    // --- Subscriber ---
     subscriber =  rcl_get_zero_initialized_subscription();
    rclc_subscription_init(&subscriber, &node, type_support_string_sub, "planned_trajectory", &custom_qos);
    // --- Executor ---
    rclc_executor_t executor;
    executor = rclc_executor_get_zero_initialized_executor();
    rclc_executor_init(&executor, &support.context, 2, &allocator);
    rclc_executor_add_subscription(
        &executor,
        &subscriber,
        &msg,
        &trajectory_callback,
        ON_NEW_DATA);

    // --- Spin forever ---
    while(true)
    {

        rclc_executor_spin_some(&executor, RCL_MS_TO_NS(100));

    }
    //  /* USER CODE END 5 */
}


void executeTrajectoryTask(void *argument){


	while(true){

		if(trajectoryStatus == true){
			trajectoryStatus = false;
		}
		 HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
		osDelay(100);

	}
}
/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */
