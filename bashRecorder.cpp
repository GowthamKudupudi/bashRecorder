#include <iostream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <sys/wait.h>
#include <vector>
#include <cstring>
#include <cstdio>
#include <fcntl.h>
#include <fstream>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <FFJSON.h>

FF_LOG_TYPE fflAllowedType = FFL_NOTICE;
//DLLExport
unsigned int fflAllowedLevel = 0;
using namespace std;
// Function to get current timestamp
std::string get_timestamp() {
   auto now = std::chrono::system_clock::now();
   std::time_t current_time = std::chrono::system_clock::to_time_t(now);
   std::stringstream ss;
   ss << std::put_time(std::localtime(&current_time), "%Y-%m-%d %H:%M:%S");
   return ss.str();
}

// Function to escape string for JSON
std::string escape_json_string(const std::string& s) {
   std::string escaped_s = "";
   for (char c : s) {
      switch (c) {
         case '"': escaped_s += "\\\""; break;
         case '\\': escaped_s += "\\\\"; break;
         case '\b': escaped_s += "\\b"; break;
         case '\f': escaped_s += "\\f"; break;
         case '\n': escaped_s += "\\n"; break;
         case '\r': escaped_s += "\\r"; break;
         case '\t': escaped_s += "\\t"; break;
         default: 
            if (c >= 0x00 && c <= 0x1f) { // Remove other control characters
               // Do nothing, effectively removing the character
            } else {
               escaped_s += c; 
            }
            break;
      }
   }
   return escaped_s;
}

// Structure to hold a command and its output
struct CommandRecord {
   std::string command;
   std::string output;
   std::string timestamp;
};

// Structure to hold a task
struct TaskRecord {
   std::string description;
   string thought;
   std::vector<CommandRecord> commands;
   string asstTalk;
};

// Global variable to store current task records
TaskRecord current_task;
void save_harmony_format();
// Function to start a new task
void start_new_task () {
   std::cout << "\n--- Starting New Task ---\n";
   std::cout << "Please enter a description for the new task: ";
   std::getline(std::cin, current_task.description);
   if (current_task.description.length()) {
      std::cout << "Task: " << current_task.description << "\n";
      save_harmony_format();
      current_task.commands.clear();
      current_task.thought.clear();
      std::cout << "-------------------------\n";
   }
   std::cout << "think: ";
   std::getline(std::cin, current_task.thought);
}

// Function to log a command and its output
void log_command(const std::string& command, const std::string& output) {
   current_task.commands.push_back({
         command,
         output,
         get_timestamp()
      });
}
FFJSON outJson("file://bashRecord.json");
void save_harmony_format() {
   std::ofstream outfile("training_data.jsonl", std::ios_base::app);
   if (!outfile.is_open()) {
      std::cerr << "Error: Could not open training_data.jsonl for writing.\n";
      return;
   }
   string usrCnt;
   if (current_task.commands.size()) {
      FFJSON& asstRole= outJson[outJson.size];
      asstRole["role"]="assistant";
      string cnt =  "```bash\n";
      for (size_t i = 0; i < current_task.commands.size(); ++i) {
         cnt+=current_task.commands[i].command;
         if (i < current_task.commands.size() - 1) {
            outfile << ", ";
         }
         cnt+="\n";
      }
      cnt += "```\n";
      //asstRole["content"]=escape_json_string(cnt);
      asstRole["content"]="<think>"+current_task.thought+"</think>\n"+cnt+
         current_task.asstTalk+"\n";
      cnt.pop_back();
      cnt+="output\n";
      for (size_t i = 0; i < current_task.commands.size(); ++i) {
         cnt+=current_task.commands[i].output;
         cnt+="\n";
      }
      cnt+="```\n\n";
      usrCnt=cnt;
   }
   usrCnt += current_task.description;
   FFJSON& userRole=outJson[outJson.size];
   userRole["role"]="user";
   //userRole["content"]=escape_json_string(usrCnt);
   userRole["content"]=usrCnt;
   outJson.save(true);
   std::cout << "Task saved to training_data.json\n";
}

int main() {
   int to_bash[2];   // parent -> bash
   int from_bash[2]; // bash -> parent

   if (pipe(to_bash) == -1 || pipe(from_bash) == -1) {
      perror("pipe");
      return 1;
   }

   pid_t pid = fork();
   if (pid == -1) {
      perror("fork");
      return 1;
   }

   if (pid == 0) {
      // Child: bash process
      dup2(to_bash[0], STDIN_FILENO);
      dup2(from_bash[1], STDOUT_FILENO);
      dup2(from_bash[1], STDERR_FILENO);

      close(to_bash[1]);
      close(from_bash[0]);

      execl("/bin/bash", "bash", "--norc", "--noprofile", NULL);
      perror("execl");
      _exit(1);
   }

   // Parent
   close(to_bash[0]);
   close(from_bash[1]);

   // Set non-blocking read
   fcntl(from_bash[0], F_SETFL, O_NONBLOCK);
   FILE* bp = fdopen(from_bash[0], "r");
   
   std::string output;
   std::string cmd;
   const std::string marker = "__END__";

   // Set a known PS1 prompt so we can detect completion
   std::string init = "export PS1=\"\"\n";
   write(to_bash[1], init.c_str(), init.size());
   if (!outJson)
      outJson.init("[]");
   start_new_task(); // Start the first task

   std::cout << "Persistent bash shell (type \'done\' to save task and start new, \'exit\' to quit)\n";
   size_t pos;
   bool ml = false, done = false;
   string full_cmd;
   while (true) {
      if (!ml) {
         cmd.clear();
         std::cout << "bash> ";
      }
      if (!std::getline(std::cin, cmd)) break;

      if (cmd == "done") {
         std::cout << "asstTalk: ";
         std::getline(std::cin, current_task.asstTalk);
         start_new_task();
         continue;
      } else if (cmd == "exit") {
         std::string exit_cmd = "exit\n";
         write(to_bash[1], exit_cmd.c_str(), exit_cmd.size());
         current_task.description.clear();
         save_harmony_format();
         break;
      }

      // Append marker echo to detect command completion
      if (cmd.find("EOF")!=string::npos) {
         ml=!ml;
      }
      full_cmd+=cmd+"\n";
      if (!ml) {
         full_cmd += "echo " + marker + "\n";
         cout << full_cmd << endl;
         write(to_bash[1], full_cmd.c_str(), full_cmd.size());
         output.clear();
         done=false;
         while (!done) {
            char ch;
            ssize_t count = 0;
            while ((ch = fgetc(bp)) != EOF) {
               output+=ch;
               ++count;
            }
            if (count > 0) {
               if (output.find(marker) != std::string::npos) {
                  done = true;
               }
            } else {
               usleep(1000); // Avoid busy loop
            }
         }

         // Remove the marker from output
         pos = output.find(marker);
         if (pos != std::string::npos) {
            output.erase(pos);
         }
         cout << output;
         log_command(full_cmd, output); // Log the command and its output
         full_cmd.clear();
      }
   }

   close(to_bash[1]);
   close(from_bash[0]);
   waitpid(pid, NULL, 0);
   return 0;
}
