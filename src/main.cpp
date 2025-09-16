#include <iostream>
#include <vector>
#include <filesystem>
#include <fstream>
#include <unordered_set>
#include <deque>

using vstr = std::vector<std::string>;

void parse_arg(vstr& arg) {

    std::string file;
    std::string output;

    for(size_t i = 0 ; i < arg.size(); ++i) {
        if(arg[i] == "-a") {
            ++i;
            file = arg[i];
        } else if(arg[i] == "-o") {
            ++i;
            output = arg[i];
        }
    }
}

std::unordered_set<char> sets {/*'1','2','3','4','5','6','7','8','9','0',*/
                               '=','.',',','+','-','[',']','{','}','(',')',
                               '\n','\t','\'','\0','"', '\\', '/', '?','|',
                               '`','!','@','#','$','%','^','&','*',':',';'};

enum class TYPE {
    IDENTIFER,
    NUMBER,
    ASSIGN,
    OPERATOR,
    KEYWORD,
    UNKNOWN
};

struct TOKENS {
    TYPE type;
    std::string name;
};

std::unordered_set<std::string> keyword { "imp", "as", "func", "end", "ret" };

std::unordered_set<std::string> Operator { "=","+","-","/","*","|","^","&","%","$","!","@","#", "\\"};

std::unordered_set<std::string> number { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };

std::string raw_string(const vstr& arg) {
    bool in_string = false;
    std::string result;

    auto is_escape = [](const vstr& arg, size_t i) -> bool {
        size_t count = 0;
        while (i > 0 && arg[--i] == "\\") {
            ++count;
        }
        return count % 2 == 1;
    };

    vstr temp;
    std::string tempStr;
    for(size_t i = 0 ;i < arg.size(); ++i) {
        if(arg[i] == "\"" && !is_escape(arg, i)) {
            if(!in_string) {
                in_string = true;
                tempStr += arg[i];
                temp.push_back(std::move(tempStr));
                tempStr.clear();
            } else {
                tempStr += arg[i];
                temp.push_back(std::move(tempStr));
                tempStr.clear();
                break;
            }
        } else if(arg[i] == "\"" && is_escape(arg, i)){
            tempStr += arg[i];
            temp.push_back(std::move(tempStr));
            tempStr.clear();
        } else if(in_string) {
            tempStr += arg[i];
            temp.push_back(std::move(tempStr));
            tempStr.clear();
        }
    }
    vstr temp_;
    for (size_t i = 0; i < temp.size(); i++) {
        if(temp[i] == "\\") {
            std::string str1;
            std::string temp__ = temp[i + 1];
            
            if(temp__.length() != 1) {
                str1 = temp__.substr(0, 1);
                std::string str2 = temp__.substr(1, temp__.length() - 1);

                std::string escape = temp[i]+str1;
                temp_.push_back(std::move(escape));
                temp_.push_back(std::move(str2));
                ++i;
            } else {
                std::string escape = temp[i]+temp__;
                temp_.push_back(escape);
                ++i;
            }


        } else if(temp[i] != "\"") {
            temp_.push_back(std::move(temp[i]));
        }
    }
    for(const auto& a : temp_)
        std::cout << "[" << a << "]";
    return result;
}

void parse() {
    std::ifstream source{"source.ebds"};
    std::string text;
    std::string temp;
    vstr result;
    std::vector<vstr> result_;
    
    while (std::getline(source, text)) {
        temp.clear();
        result.clear();
        for (auto& ch : text) {
            // if (ch == ' ') {
            //     if(!temp.empty()) {
            //         result.push_back(std::move(temp));
            //         temp.clear();
            //     }
            //     continue;
            // }
            // else 
            if (!sets.contains(ch)) {
                temp += ch;
            } else {
                if (!temp.empty()) {
                    result.push_back(std::move(temp));
                    temp.clear();
                }
                temp += ch;
                result.push_back(std::move(temp));
                temp.clear();
            }
        }
        if (!temp.empty()) {
            result.push_back(std::move(temp));
            temp.clear();
        }

        // tokenizers(result);
        // result_.push_back(std::move(result));
        raw_string(result);
    }

    source.close();

    for(auto& a : result_) {
        for(auto& c : a) {
            std::cout << "[" + c + "]";
        }
        std::cout << "\n";
    }
}

int main(int argc, char** argv) {
    // vstr text{argv + 1, argv + argc};
    parse();
    // parse_arg(text);
}