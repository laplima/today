# TODAY

This app keeps track of your daily tasks and helps you manage your time efficiently.

Type in all the tasks you have for **today**. Choose a task to execute and type CTRL-C to pause it, mark it as finished, or switch to another task. A report of completed tasks is saved in your "home" directory.

<img src="images/today2.png" alt="today" style="zoom:40%;" />

| Input     | Description                                                  | Example  |
| --------- | ------------------------------------------------------------ | -------- |
| `h`       | Shows help                                                   | `h`      |
| `[#]`     | Type the number of the activity to start it.                 | `2`      |
| `[ENTER]` | Starts the first activity.                                   |          |
| `n`       | Type `n` to enter new activities.                            | `n`      |
| `d`       | Type `d` followed by the number of the activity to delete.   | `d2`     |
| `r`       | Type `r` followed by a list of activity indexes to rearrange the activities. Activity numbers that were not specified in the list will remain at the end in their original order. | `r3,2,1` |
| `p`       | Toggle postpone status (i.e., dimm) of a given activity.     | `p2`     |
| `x `      | Type `x` to exit the application (incompleted tasks are automatically saved). |          |

## Features

- Add, execute, and delete tasks
- Mark tasks as completed
- Track time spent in each task.

## Compiling and Running the Application

#### Library dependencies

* [nlohmann/json](https://github.com/nlohmann/json) – JSON library
* [libfmt](https://github.com/fmtlib/fmt) – just for text coloring

C++ 23 required.

#### Compile with (using CMake/Ninja):

```bash
cd today
cmake --preset=ci-default --fresh # -DCMAKE_PREFIX_PATH=<colibry_install>/lib/cmake
cmake --build build --clean-first
```
> Note1: If you have the COLIBRY libraries installed in a non-standard location, you may need to specify the path to the CMake configuration files for those libraries using the `-DCMAKE_PREFIX_PATH` option.

#### Run the application with:

```bash
build/today
```

The activity list will be saved in the file `activities.json` located at `~/Library/Application Support/today` (on macOS).

### Future work

* [ ] Save the activities file in the current system's configuration folder (currently, it is saved in macOS' application support directory).
* [ ] Command-line parameters (activity file location, custom time zone, sound alarms, etc.)
* [ ] Set deadlines and reminders.
* [ ] Organize tasks by categories
* [ ] Sync tasks across devices
* [ ] User-friendly interface

## Author

Copyright (C) 2025-26 by Luiz A. de P. Lima Jr. 

luiz@laplima.net
