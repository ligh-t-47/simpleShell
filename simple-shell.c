// Necessary header files.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>


// An array to store the command entered by user.
char input[1000];


// A struct to store information about the command entered.
// Stores the command, it's PID, execution time and duration.
typedef struct History {
    char command[1000];
    pid_t pids[100];
    int pid_count;
    time_t execTime;
    double duration;
} History;


// An array to store previous commands entered.
History history[100];
int history_cnt = 0;


// Function to handle Ctrl+C signal which terminates
// the shell and provides execution details stored in History struct.
void print_details();
volatile sig_atomic_t shell = 1;
static void my_handler(int signum) {
    if (signum == SIGINT) {
        shell = 0;    
    }
}


// A function to display the shell prompt
// and read commands from user.
char* read_user_input() {

    int n;
    write(1, "simple-shell$ ", 14);
    n = read(0, input, 999);

    // Error handling incase 'read' fails or no input provided.
    if (n < 0) {
        if (!shell) {
            return NULL;
        }
        perror("read : Error reading input");
        return NULL;
    }   
    if (n == 0) {
        return NULL;
    }

    input[n] = '\0';
    if (input[n - 1] == '\n') {
        input[n - 1] = '\0';
    }

    return input;
}


// Function to split the commands by ' ' into individual arguments
// and store each argument in an array.
void parse_arguments(char *command, char **args) {

    int argc = 0;
    char *token = strtok(command, " \t");
    while (token != NULL) {
        args[argc] = token;
        argc++;
        token = strtok(NULL, " \t");
    }
    args[argc] = NULL;
}


// A function to count the number of pipes
// (if any) in the command entered.
int count_pipes(char *command) {

    int pipe_no = 0;
    int i = 0;

    while (command[i] != '\0') {
        if (command[i] == '|') {
            pipe_no++;
        }
        i++;
    }
    return pipe_no;
}


// A function to split the pipe commands by '|'
// and stores positions of each '|' in an array.
void split_pipes(char *command, int pipe_no, char **commands) {

    int pipe_arr[pipe_no];
    int i = 0;
    int j = 0;

    while (command[i] != '\0') {
        if (command[i] == '|') {
            pipe_arr[j] = i;
            j++;
        }
        i++;
    }

    commands[0] = command;
    for (i = 0; i < pipe_no; i++) {
        command[pipe_arr[i]] = '\0';
        commands[i + 1] = &command[pipe_arr[i] + 1];
    }
}



// This function checks for errors in pipes
int valid_pipes(char *command) {
    int i = 0;
    int has_command = 0;

    while (command[i] != '\0') {
        if (command[i] == ' ' || command[i] == '\t') {
            i++;
            continue;
        }
        if (command[i] == '|') {
            if (!has_command) {
                return 0;
            }
            has_command = 0;
        }
        else {
            has_command = 1;
        }
        i++;
    }

    if (!has_command) {
        return 0;
    }
    return 1;
}


// Function which creates the pipes as required,
// and then creates the child processes
// and then executes them.
int pipes(char *command, int pipe_no, History *h) {

    char *commands[pipe_no + 1];
    char *args[pipe_no + 1][100];
    int fd[pipe_no][2];
    pid_t pids[pipe_no + 1];
    int i, j;


    // Splits the pipe and parses each argument in the pipe.
    split_pipes(command, pipe_no, commands);

    for (i = 0; i < pipe_no + 1; i++) {
        parse_arguments(commands[i], args[i]);
    }


    // Creates the required pipes and
    // error handling if 'pipe' fails.
    for (i = 0; i < pipe_no; i++) {
        if (pipe(fd[i]) < 0) {
            perror("pipe : Error creating pipe");
            return 0;
        }
    }


    // Creates child processes for each command in pipe.
    for (i = 0; i < pipe_no + 1; i++) {

        // Uses 'fork' syscall to create child process
        // and error handling incase 'fork' fails.
        pid_t pid = fork();

        if (pid < 0) {
            perror("fork : Error creating child process");
            return 0;
        }

        // Code executed by child.
        if (pid == 0) {

            if (signal(SIGINT, SIG_DFL) == SIG_ERR) {
                perror("signal : Error setting default signal handling");
                exit(1);
            }

            // For all except the first command,
            // takes input from the previous pipe.
            if (i > 0) {
                if (dup2(fd[i - 1][0], 0) < 0) {
                    perror("dup2 : Error setting up input redirection");
                    exit(1);
                }
            }

            // For all except the last command,
            // sends output to the next pipe.
            if (i < pipe_no) {
                if (dup2(fd[i][1], 1) < 0) {
                    perror("dup2 : Error setting up output redirection");
                    exit(1);
                }
            }

            // Close the file descriptors not needed by child.
            for (j = 0; j < pipe_no; j++) {
                if (close(fd[j][0]) < 0) {
                    perror("close : Error closing pipe");
                }
                if (close(fd[j][1]) < 0) {
                    perror("close : Error closing pipe");
                }
            }

            // Replace the child process using 'execvp' syscall
            // and error handling incase 'execvp' fails.
            execvp(args[i][0], args[i]);
            perror("execvp : Error executing command");
            exit(1);
        }

        // Parent stores pids of all child processes.
        pids[i] = pid;
        h->pids[h->pid_count] = pid;
        h->pid_count++;
    }

    // Parent closes file descriptors not needed.
    for (i = 0; i < pipe_no; i++) {
        if (close(fd[i][0]) < 0) {
            perror("close : Error closing pipe");
        }
        if (close(fd[i][1]) < 0) {
            perror("close : Error closing pipe");
        }
    }

    // Parent waits for all children to finish
    // executing using 'waitpid' syscall
    // and error handling incase 'waitpid' fails.
    for (i = 0; i < pipe_no + 1; i++) {
        if (waitpid(pids[i], NULL, 0) < 0) {
            if (!shell) {
                return 1;
            }
            perror("waitpid : Error waiting for child process");
            return 0;
        }
    }
    return 1;
}


// Function to execute the command and
// to stores its execution details.
int create_process_and_run(char *command, History *h) {

    // Records start time of the command
    // execution and saves it.
    struct timespec start, end;
    if (clock_gettime(CLOCK_MONOTONIC, &start) < 0) {
        perror("clock_gettime : Error recording start time");
        return 0;
    }
    h->execTime = time(NULL);
    h->pid_count = 0;


    // To display all previous commands
    // when 'history' command is entered.
    if (strcmp(command, "history") == 0) {

        for (int i = 0; i < history_cnt - 1; i++) {
            char buffer[1200];
            snprintf(buffer, sizeof(buffer), "%d %s\n", i + 1, history[i].command);
            write(1, buffer, strlen(buffer));
        }
    }

    // Code which runs when there are no pipes.
    else if (count_pipes(command) == 0) {

        char *args[100];
        parse_arguments(command, args);
        if (args[0] == NULL) {
            return 1;
        }

        // Creates Child Process using 'fork'
        // and error handling incase 'fork' fails.
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork : Error creating child process");
            return 0;
        }

        // Code run by child.
        if (pid == 0) {
            // Use 'execvp' syscall to execute command
            // and error handling incase 'execvp' fails.
            if (signal(SIGINT, SIG_DFL) == SIG_ERR) {
                perror("signal : Error setting default signal handling");
                exit(1);
            }
            execvp(args[0], args);
            perror("execvp : Error executing command");
            exit(1);
        }

        // Parent stores PID of child.
        h->pids[h->pid_count] = pid;
        h->pid_count++;

        // Parent waits for child to exit using 'waitpid' syscall
        // and error handling incase 'waitpid' fails.
        if (waitpid(pid, NULL, 0) < 0) {
            if (!shell) {
                return 1;
            }
            perror("waitpid : Error waiting for child process");
            return 0;
        }
    }
    

    // Code incase there are pipes.
    else {

        // Checks for errors in pipes
        if (!valid_pipes(command)) {
            write(1, "Error: Invalid pipe usage\n", 26);
            return 1;
        }

        int pipe_no = count_pipes(command);

        // Checks if pipeline has too many commands.
        if (pipe_no + 1 > 100) {
            write(1, "Error: Too many commands in pipeline\n", 37);
            return 1;
        }
        // Runs the pipes function.
        if (!pipes(command, pipe_no, h)) {
            return 0;
        }

    }

    // Records and stores total execution time.
    if (clock_gettime(CLOCK_MONOTONIC, &end) < 0) {
        perror("clock_gettime : Error recording end time");
        return 0;
    }    
    h->duration = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    return 1;
}


// Function to store the command
// in history and execute it.
int launch(char *command) {

    // Error handling incase more than 100 entries in history.
    if (history_cnt >= 100) {
        write(1, "History limit reached\n", 22);
        return 0;
    }


    // Executes the command and stores it in history.
    strcpy(history[history_cnt].command, command);
    history[history_cnt].pid_count = 0;
    int status = create_process_and_run(command, &history[history_cnt]);
    history_cnt++;
    return status;
}


// Main shell loop which reads
// and executes commands.
void shell_loop() {

    // Shell keeps running until status becomes false
    // or program terminated by Ctrl+C.
    int status = 1;
    do {
        char *command = read_user_input();

        // Error handling incase
        // input cant be read.
        if (command == NULL) {
            break;
        }
        if (command[0] == '\0') {
            continue;
        }
        if (!shell) {
            break;
        }

        status = launch(command);
    } while (status && shell);
}


// Function to display execution details of all
// the commands when shell terminates.
void print_details() {

    // Shell termination message.
    write(1, "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n", strlen("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n"));
    write(1, "             GROUP 43's SIMPLE-SHELL EXITING...\n", strlen("             GROUP 43's SIMPLE-SHELL EXITING...\n"));
    write(1, "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n", strlen("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n"));

    // Loops through the history struct.
    for (int i = 0; i < history_cnt; i++) {
        char buffer[1500];
        // Displays command number and command entered.
        snprintf(buffer, sizeof(buffer), "\n%d. %s\n", i + 1, history[i].command);
        write(1, buffer, strlen(buffer));

        // Displays PIDs created for command.
        write(1, "   PID: ", 8);
        if (history[i].pid_count == 0) {
            write(1, "N/A", 3);
        }

        else {
            for (int j = 0; j < history[i].pid_count; j++) {
                snprintf(buffer, sizeof(buffer), "%d", history[i].pids[j]);
                write(1, buffer, strlen(buffer));
                if (j < history[i].pid_count - 1) {
                    write(1, ", ", 2);
                }
            }
        }
        write(1, "\n", 1);

        // Displays execution time of the command.
        snprintf(buffer, sizeof(buffer), "   TIME: %s", ctime(&history[i].execTime));
        write(1, buffer, strlen(buffer));

        // Displays duration of the command.
        snprintf(buffer, sizeof(buffer), "   DURATION: %.4f seconds\n", history[i].duration);
        write(1, buffer, strlen(buffer));
    }
}


// Main function of our program.
int main() {

    // Creating a struct for signal handling.
    struct sigaction sig;
    memset(&sig, 0, sizeof(sig));
    sig.sa_handler = my_handler;
    // Error handling incase 'sigaction' fails.
    if (sigaction(SIGINT, &sig, NULL) < 0) {
        perror("sigaction : Error setting up signal handling");
        return 1;
    }

    // Runs the main shell loop.
    shell_loop();
    print_details();

    return 0;
}
