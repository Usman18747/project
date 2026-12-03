#define _WIN32_WINNT 0x0601
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <string>
#include <cctype>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

// ============================================================================
// Constants & Enumerations (No struct, No vector)
// ============================================================================
const int PORT = 8080;
const int MAX_STUDENTS = 100;
const int MAX_SUBJECTS = 5;
const int MAX_ASSIGNMENTS = 50;
const int MAX_PARAMS = 32;

const string STUDENTS_FILE = "students.txt";
const string ASSIGNMENTS_FILE = "assignments.txt";
const string SUBMISSIONS_FILE = "submissions.txt";

const string SUBJECT_NAMES[MAX_SUBJECTS] = {
    "PF", "ICT", "Calculus", "English", "Physics"
};

enum AcademicStanding {
    PROBATION = 0,
    GOOD_STANDING = 1,
    DEANS_LIST = 2
};

// ============================================================================
// String, Formatting & HTML Safety Helpers
// ============================================================================
string trimString(const string& str) {
    size_t start = 0;
    while (start < str.length() && isspace(static_cast<unsigned char>(str[start]))) {
        start++;
    }
    size_t end = str.length();
    while (end > start && isspace(static_cast<unsigned char>(str[end - 1]))) {
        end--;
    }
    return str.substr(start, end - start);
}

string toLowerString(string str) {
    for (size_t i = 0; i < str.length(); i++) {
        str[i] = static_cast<char>(tolower(static_cast<unsigned char>(str[i])));
    }
    return str;
}

string formatDecimal(double value, int precision) {
    ostringstream oss;
    oss << fixed << setprecision(precision) << value;
    return oss.str();
}

string sanitizePipe(string value) {
    for (size_t i = 0; i < value.length(); i++) {
        if (value[i] == '|') {
            value[i] = '-';
        }
    }
    return trimString(value);
}

string escapeHtml(const string& input) {
    string out;
    out.reserve(input.length());
    for (size_t i = 0; i < input.length(); i++) {
        switch (input[i]) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default:   out += input[i]; break;
        }
    }
    return out;
}

string urlDecode(const string& encoded) {
    string decoded;
    for (size_t i = 0; i < encoded.length(); i++) {
        if (encoded[i] == '+') {
            decoded += ' ';
        } else if (encoded[i] == '%' && i + 2 < encoded.length()) {
            string hexStr = encoded.substr(i + 1, 2);
            char ch = static_cast<char>(strtol(hexStr.c_str(), NULL, 16));
            decoded += ch;
            i += 2;
        } else {
            decoded += encoded[i];
        }
    }
    return decoded;
}

string urlEncode(const string& raw) {
    ostringstream oss;
    for (size_t i = 0; i < raw.length(); i++) {
        unsigned char c = static_cast<unsigned char>(raw[i]);
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            oss << c;
        } else if (c == ' ') {
            oss << '+';
        } else {
            oss << '%' << uppercase << hex << setw(2) << setfill('0') << static_cast<int>(c);
        }
    }
    return oss.str();
}

void replaceAll(string& target, const string& placeholder, const string& replacement) {
    size_t pos = 0;
    while ((pos = target.find(placeholder, pos)) != string::npos) {
        target.replace(pos, placeholder.length(), replacement);
        pos += replacement.length();
    }
}

string readTextFile(const string& path) {
    ifstream inFile(path.c_str(), ios::binary);
    if (!inFile.is_open()) {
        return "";
    }
    ostringstream oss;
    oss << inFile.rdbuf();
    return oss.str();
}

// ============================================================================
// URL Query / Form Parsing (Parallel Arrays, No vector/struct)
// ============================================================================
void parseFormParams(const string& data, string keys[], string vals[], int& count) {
    count = 0;
    if (data.empty()) return;

    stringstream ss(data);
    string pair;
    while (getline(ss, pair, '&') && count < MAX_PARAMS) {
        size_t eqPos = pair.find('=');
        if (eqPos == string::npos) {
            keys[count] = urlDecode(pair);
            vals[count] = "";
        } else {
            keys[count] = urlDecode(pair.substr(0, eqPos));
            vals[count] = urlDecode(pair.substr(eqPos + 1));
        }
        count++;
    }
}

string getParam(const string keys[], const string vals[], int count, const string& targetKey) {
    for (int i = 0; i < count; i++) {
        if (keys[i] == targetKey) {
            return vals[i];
        }
    }
    return "";
}

bool tryParseInt(const string& s, int minVal, int maxVal, int& outVal) {
    string trimmed = trimString(s);
    if (trimmed.empty()) return false;
    try {
        size_t idx = 0;
        int val = stoi(trimmed, &idx);
        if (idx != trimmed.length()) return false;
        if (val < minVal || val > maxVal) return false;
        outVal = val;
        return true;
    } catch (...) {
        return false;
    }
}

bool tryParseFloat(const string& s, float minVal, float maxVal, float& outVal) {
    string trimmed = trimString(s);
    if (trimmed.empty()) return false;
    try {
        size_t idx = 0;
        float val = stof(trimmed, &idx);
        if (idx != trimmed.length()) return false;
        if (val < minVal || val > maxVal) return false;
        outVal = val;
        return true;
    } catch (...) {
        return false;
    }
}

// ============================================================================
// Academic & Parallel Array Helpers
// ============================================================================
float marksToGradePoints(float mark) {
    if (mark >= 85.0f) return 4.0f;
    else if (mark >= 80.0f) return 3.67f;
    else if (mark >= 75.0f) return 3.33f;
    else if (mark >= 70.0f) return 3.00f;
    else if (mark >= 65.0f) return 2.67f;
    else if (mark >= 60.0f) return 2.33f;
    else if (mark >= 55.0f) return 2.00f;
    else if (mark >= 50.0f) return 1.67f;
    else return 0.0f;
}

float calculateGPA(const float studentMarks[], int subjectCount) {
    float totalPoints = 0.0f;
    for (int i = 0; i < subjectCount; i++) {
        totalPoints += marksToGradePoints(studentMarks[i]);
    }
    return totalPoints / subjectCount;
}

float calculateAttendancePercent(int totalCls, int attendedCls) {
    if (totalCls <= 0) return 0.0f;
    return (static_cast<float>(attendedCls) / totalCls) * 100.0f;
}

AcademicStanding getAcademicStanding(float gpa) {
    if (gpa >= 3.50f) return DEANS_LIST;
    else if (gpa >= 2.00f) return GOOD_STANDING;
    else return PROBATION;
}

string standingToString(AcademicStanding standing) {
    switch (standing) {
        case DEANS_LIST:    return "Dean's List";
        case GOOD_STANDING: return "Good Standing";
        case PROBATION:     return "Probation";
        default:            return "Unknown";
    }
}

string standingBadgeClass(AcademicStanding standing) {
    switch (standing) {
        case DEANS_LIST:    return "badge-success";
        case GOOD_STANDING: return "badge-info";
        case PROBATION:     return "badge-danger";
        default:            return "badge-info";
    }
}

void computeClassStats(const float* gpasPtr, int count, float* avgOut, float* maxOut) {
    if (count <= 0) {
        *avgOut = 0.0f;
        *maxOut = 0.0f;
        return;
    }
    float sum = 0.0f;
    float best = *gpasPtr;
    for (int i = 0; i < count; i++) {
        float current = *(gpasPtr + i);
        sum += current;
        if (current > best) best = current;
    }
    *avgOut = sum / count;
    *maxOut = best;
}

int findStudentIndexLinear(const int rollNos[], int studentCount, int rollNo) {
    for (int i = 0; i < studentCount; i++) {
        if (rollNos[i] == rollNo) return i;
    }
    return -1;
}

int findAssignmentIndex(const int assignIds[], int assignCount, int assignId) {
    for (int i = 0; i < assignCount; i++) {
        if (assignIds[i] == assignId) return i;
    }
    return -1;
}

void swapStudents(
    int i, int j,
    int rollNos[], string names[], string departments[], int semesters[],
    float marks[][MAX_SUBJECTS], float gpas[],
    int totalClasses[], int attendedClasses[],
    float assignScores[][MAX_ASSIGNMENTS], int assignCount
) {
    if (i == j) return;

    int tmpInt = rollNos[i]; rollNos[i] = rollNos[j]; rollNos[j] = tmpInt;

    string tmpStr = names[i]; names[i] = names[j]; names[j] = tmpStr;
    tmpStr = departments[i]; departments[i] = departments[j]; departments[j] = tmpStr;

    tmpInt = semesters[i]; semesters[i] = semesters[j]; semesters[j] = tmpInt;

    for (int s = 0; s < MAX_SUBJECTS; s++) {
        float tmpMark = marks[i][s];
        marks[i][s] = marks[j][s];
        marks[j][s] = tmpMark;
    }

    float tmpFloat = gpas[i]; gpas[i] = gpas[j]; gpas[j] = tmpFloat;

    tmpInt = totalClasses[i]; totalClasses[i] = totalClasses[j]; totalClasses[j] = tmpInt;
    tmpInt = attendedClasses[i]; attendedClasses[i] = attendedClasses[j]; attendedClasses[j] = tmpInt;

    for (int a = 0; a < assignCount; a++) {
        float tmpScore = assignScores[i][a];
        assignScores[i][a] = assignScores[j][a];
        assignScores[j][a] = tmpScore;
    }
}

// ============================================================================
// Sorting & Searching (Bubble Sort & Binary Search)
// ============================================================================
void sortStudentsByRollNo(
    int rollNos[], string names[], string departments[], int semesters[],
    float marks[][MAX_SUBJECTS], float gpas[],
    int totalClasses[], int attendedClasses[],
    float assignScores[][MAX_ASSIGNMENTS], int assignCount, int studentCount
) {
    for (int i = 0; i < studentCount - 1; i++) {
        bool swapped = false;
        for (int j = 0; j < studentCount - i - 1; j++) {
            if (rollNos[j] > rollNos[j + 1]) {
                swapStudents(j, j + 1, rollNos, names, departments, semesters,
                             marks, gpas, totalClasses, attendedClasses,
                             assignScores, assignCount);
                swapped = true;
            }
        }
        if (!swapped) break;
    }
}

void sortStudentsByGPA(
    int rollNos[], string names[], string departments[], int semesters[],
    float marks[][MAX_SUBJECTS], float gpas[],
    int totalClasses[], int attendedClasses[],
    float assignScores[][MAX_ASSIGNMENTS], int assignCount,
    int studentCount, bool descending
) {
    for (int i = 0; i < studentCount - 1; i++) {
        bool swapped = false;
        for (int j = 0; j < studentCount - i - 1; j++) {
            bool shouldSwap = descending ? (gpas[j] < gpas[j + 1])
                                         : (gpas[j] > gpas[j + 1]);
            if (shouldSwap) {
                swapStudents(j, j + 1, rollNos, names, departments, semesters,
                             marks, gpas, totalClasses, attendedClasses,
                             assignScores, assignCount);
                swapped = true;
            }
        }
        if (!swapped) break;
    }
}

int binarySearchByRollNo(
    int rollNos[], string names[], string departments[], int semesters[],
    float marks[][MAX_SUBJECTS], float gpas[],
    int totalClasses[], int attendedClasses[],
    float assignScores[][MAX_ASSIGNMENTS], int assignCount,
    int studentCount, int targetRollNo
) {
    sortStudentsByRollNo(rollNos, names, departments, semesters, marks, gpas,
                         totalClasses, attendedClasses, assignScores, assignCount, studentCount);
    int low = 0;
    int high = studentCount - 1;
    while (low <= high) {
        int mid = low + (high - low) / 2;
        if (rollNos[mid] == targetRollNo) return mid;
        else if (rollNos[mid] < targetRollNo) low = mid + 1;
        else high = mid - 1;
    }
    return -1;
}

// ============================================================================
// File Persistence (Identical Format to main.cpp)
// ============================================================================
void saveStudentsToFile(
    const int rollNos[], const string names[], const string departments[],
    const int semesters[], const float marks[][MAX_SUBJECTS], const float gpas[],
    const int totalClasses[], const int attendedClasses[], int studentCount
) {
    ofstream outFile(STUDENTS_FILE.c_str());
    if (!outFile.is_open()) return;

    for (int i = 0; i < studentCount; i++) {
        outFile << rollNos[i] << "|"
                << names[i] << "|"
                << departments[i] << "|"
                << semesters[i] << "|";
        for (int s = 0; s < MAX_SUBJECTS; s++) {
            outFile << marks[i][s] << "|";
        }
        outFile << gpas[i] << "|"
                << totalClasses[i] << "|"
                << attendedClasses[i] << "\n";
    }
    outFile.close();
}

void saveAssignmentsToFile(
    const int assignIds[], const string assignSubjects[],
    const string assignTitles[], const string assignDueDates[],
    const int assignMaxMarks[], const string assignStatus[], int assignCount
) {
    ofstream outFile(ASSIGNMENTS_FILE.c_str());
    if (!outFile.is_open()) return;

    for (int i = 0; i < assignCount; i++) {
        outFile << assignIds[i] << "|"
                << assignSubjects[i] << "|"
                << assignTitles[i] << "|"
                << assignDueDates[i] << "|"
                << assignMaxMarks[i] << "|"
                << assignStatus[i] << "\n";
    }
    outFile.close();
}

void saveSubmissionsToFile(
    const int rollNos[], int studentCount,
    const int assignIds[], int assignCount,
    const float assignScores[][MAX_ASSIGNMENTS]
) {
    ofstream outFile(SUBMISSIONS_FILE.c_str());
    if (!outFile.is_open()) return;

    for (int s = 0; s < studentCount; s++) {
        for (int a = 0; a < assignCount; a++) {
            if (assignScores[s][a] >= 0.0f) {
                outFile << rollNos[s] << "|"
                        << assignIds[a] << "|"
                        << assignScores[s][a] << "\n";
            }
        }
    }
    outFile.close();
}

void loadStudentsFromFile(
    int rollNos[], string names[], string departments[], int semesters[],
    float marks[][MAX_SUBJECTS], float gpas[],
    int totalClasses[], int attendedClasses[], int& studentCount
) {
    studentCount = 0;
    ifstream inFile(STUDENTS_FILE.c_str());
    if (!inFile.is_open()) return;

    string line;
    while (getline(inFile, line) && studentCount < MAX_STUDENTS) {
        if (trimString(line).empty()) continue;

        stringstream ss(line);
        string field;
        string fields[12];
        int fieldIdx = 0;
        while (getline(ss, field, '|') && fieldIdx < 12) {
            fields[fieldIdx++] = field;
        }
        if (fieldIdx < 12) continue;

        try {
            rollNos[studentCount] = stoi(fields[0]);
            names[studentCount] = fields[1];
            departments[studentCount] = fields[2];
            semesters[studentCount] = stoi(fields[3]);
            for (int s = 0; s < MAX_SUBJECTS; s++) {
                marks[studentCount][s] = stof(fields[4 + s]);
            }
            gpas[studentCount] = calculateGPA(marks[studentCount], MAX_SUBJECTS);
            totalClasses[studentCount] = stoi(fields[10]);
            attendedClasses[studentCount] = stoi(fields[11]);
            studentCount++;
        } catch (...) {
            continue;
        }
    }
    inFile.close();
}

void loadAssignmentsFromFile(
    int assignIds[], string assignSubjects[], string assignTitles[],
    string assignDueDates[], int assignMaxMarks[], string assignStatus[],
    int& assignCount
) {
    assignCount = 0;
    ifstream inFile(ASSIGNMENTS_FILE.c_str());
    if (!inFile.is_open()) return;

    string line;
    while (getline(inFile, line) && assignCount < MAX_ASSIGNMENTS) {
        if (trimString(line).empty()) continue;

        stringstream ss(line);
        string field;
        string fields[6];
        int fieldIdx = 0;
        while (getline(ss, field, '|') && fieldIdx < 6) {
            fields[fieldIdx++] = field;
        }
        if (fieldIdx < 6) continue;

        try {
            assignIds[assignCount] = stoi(fields[0]);
            assignSubjects[assignCount] = fields[1];
            assignTitles[assignCount] = fields[2];
            assignDueDates[assignCount] = fields[3];
            assignMaxMarks[assignCount] = stoi(fields[4]);
            assignStatus[assignCount] = fields[5];
            assignCount++;
        } catch (...) {
            continue;
        }
    }
    inFile.close();
}

void loadSubmissionsFromFile(
    const int rollNos[], int studentCount,
    const int assignIds[], int assignCount,
    float assignScores[][MAX_ASSIGNMENTS]
) {
    for (int s = 0; s < MAX_STUDENTS; s++) {
        for (int a = 0; a < MAX_ASSIGNMENTS; a++) {
            assignScores[s][a] = -1.0f;
        }
    }

    ifstream inFile(SUBMISSIONS_FILE.c_str());
    if (!inFile.is_open()) return;

    string line;
    while (getline(inFile, line)) {
        if (trimString(line).empty()) continue;

        stringstream ss(line);
        string field;
        string fields[3];
        int fieldIdx = 0;
        while (getline(ss, field, '|') && fieldIdx < 3) {
            fields[fieldIdx++] = field;
        }
        if (fieldIdx < 3) continue;

        try {
            int rNo = stoi(fields[0]);
            int aId = stoi(fields[1]);
            float score = stof(fields[2]);
            int sIdx = findStudentIndexLinear(rollNos, studentCount, rNo);
            int aIdx = findAssignmentIndex(assignIds, assignCount, aId);
            if (sIdx != -1 && aIdx != -1) {
                assignScores[sIdx][aIdx] = score;
            }
        } catch (...) {
            continue;
        }
    }
    inFile.close();
}

// ============================================================================
// HTML Rendering Functions
// ============================================================================
string buildStudentDetailCard(
    int idx,
    const int rollNos[], const string names[], const string departments[],
    const int semesters[], const float marks[][MAX_SUBJECTS], const float gpas[],
    const int totalClasses[], const int attendedClasses[],
    const int assignIds[], const string assignTitles[], const int assignMaxMarks[],
    const float assignScores[][MAX_ASSIGNMENTS], int assignCount
) {
    float attPct = calculateAttendancePercent(totalClasses[idx], attendedClasses[idx]);
    AcademicStanding standing = getAcademicStanding(gpas[idx]);

    ostringstream oss;
    oss << "<div class='search-box'>"
        << "<h3>" << escapeHtml(names[idx]) << " (Roll No: " << rollNos[idx] << ")</h3>"
        << "<div class='detail-grid'>"
        << "<div><strong>Department:</strong> " << escapeHtml(departments[idx]) << "</div>"
        << "<div><strong>Semester:</strong> " << semesters[idx] << "</div>"
        << "<div><strong>GPA:</strong> " << formatDecimal(gpas[idx], 2)
        << " <span class='badge " << standingBadgeClass(standing) << "'>"
        << standingToString(standing) << "</span></div>"
        << "<div><strong>Attendance:</strong> " << attendedClasses[idx] << "/" << totalClasses[idx]
        << " (" << formatDecimal(attPct, 1) << "%)</div>"
        << "</div><div class='detail-grid' style='margin-top:10px;'>";

    for (int s = 0; s < MAX_SUBJECTS; s++) {
        oss << "<div><strong>" << SUBJECT_NAMES[s] << ":</strong> "
            << formatDecimal(marks[idx][s], 1) << "/100</div>";
    }
    oss << "</div>";

    if (assignCount > 0) {
        oss << "<div style='margin-top:10px; font-size:0.88rem;'><strong>Assignments:</strong> ";
        for (int a = 0; a < assignCount; a++) {
            if (a > 0) oss << " &bull; ";
            oss << escapeHtml(assignTitles[a]) << ": ";
            if (assignScores[idx][a] >= 0.0f) {
                oss << formatDecimal(assignScores[idx][a], 1) << "/" << assignMaxMarks[a];
            } else {
                oss << "Pending";
            }
        }
        oss << "</div>";
    }
    oss << "</div>";
    return oss.str();
}

string renderDashboardPage(
    int rollNos[], string names[], string departments[], int semesters[],
    float marks[][MAX_SUBJECTS], float gpas[],
    int totalClasses[], int attendedClasses[], int studentCount,
    const int assignIds[], const string assignSubjects[], const string assignTitles[],
    const string assignDueDates[], const int assignMaxMarks[], const string assignStatus[],
    float assignScores[][MAX_ASSIGNMENTS], int assignCount,
    const string& sortMode, const string& searchType, const string& searchQuery,
    const string& bannerMsg, const string& bannerType
) {
    string html = readTextFile("index.html");
    if (html.empty()) {
        return "<html><body><h1>Error: index.html not found in working directory.</h1></body></html>";
    }

    // Apply requested sort
    if (sortMode == "gpa_desc" && studentCount > 0) {
        sortStudentsByGPA(rollNos, names, departments, semesters, marks, gpas,
                          totalClasses, attendedClasses, assignScores, assignCount,
                          studentCount, true);
    } else if (sortMode == "gpa_asc" && studentCount > 0) {
        sortStudentsByGPA(rollNos, names, departments, semesters, marks, gpas,
                          totalClasses, attendedClasses, assignScores, assignCount,
                          studentCount, false);
    } else if (sortMode == "roll_asc" && studentCount > 0) {
        sortStudentsByRollNo(rollNos, names, departments, semesters, marks, gpas,
                             totalClasses, attendedClasses, assignScores, assignCount,
                             studentCount);
    }

    // 1. Status Banner
    string bannerHtml = "";
    if (!bannerMsg.empty()) {
        string cls = "alert-info";
        if (bannerType == "success") cls = "alert-success";
        else if (bannerType == "error") cls = "alert-error";
        bannerHtml = "<div class='alert " + cls + "'>" + escapeHtml(bannerMsg) + "</div>";
    }

    // 2. Stats Cards
    float avgGpa = 0.0f, maxGpa = 0.0f;
    computeClassStats(gpas, studentCount, &avgGpa, &maxGpa);
    int lowAttCount = 0;
    for (int i = 0; i < studentCount; i++) {
        if (totalClasses[i] > 0 && calculateAttendancePercent(totalClasses[i], attendedClasses[i]) < 75.0f) {
            lowAttCount++;
        }
    }

    ostringstream statsOss;
    statsOss << "<div class='stat-card'><div class='stat-label'>Total Students</div><div class='stat-value'>"
             << studentCount << "</div></div>"
             << "<div class='stat-card'><div class='stat-label'>Class Average GPA</div><div class='stat-value'>"
             << formatDecimal(avgGpa, 2) << "</div></div>"
             << "<div class='stat-card'><div class='stat-label'>Highest GPA</div><div class='stat-value'>"
             << formatDecimal(maxGpa, 2) << "</div></div>"
             << "<div class='stat-card'><div class='stat-label'>Teacher Assignments</div><div class='stat-value'>"
             << assignCount << "</div></div>"
             << "<div class='stat-card'><div class='stat-label'>Low Attendance (&lt;75%)</div><div class='stat-value'>"
             << lowAttCount << "</div></div>";

    // 3. Search Results
    string searchHtml = "";
    if (!trimString(searchQuery).empty()) {
        if (studentCount == 0) {
            searchHtml = "<div class='search-box'>No student records available to search.</div>";
        } else if (searchType == "roll") {
            int targetRoll = 0;
            if (!tryParseInt(searchQuery, 1000, 999999, targetRoll)) {
                searchHtml = "<div class='search-box'>Please enter a valid numeric Roll Number (1000-999999).</div>";
            } else {
                int foundIdx = binarySearchByRollNo(
                    rollNos, names, departments, semesters, marks, gpas,
                    totalClasses, attendedClasses, assignScores, assignCount,
                    studentCount, targetRoll
                );
                if (foundIdx != -1) {
                    searchHtml = buildStudentDetailCard(
                        foundIdx, rollNos, names, departments, semesters, marks, gpas,
                        totalClasses, attendedClasses, assignIds, assignTitles,
                        assignMaxMarks, assignScores, assignCount
                    );
                } else {
                    searchHtml = "<div class='search-box'>No student found with Roll No "
                                 + to_string(targetRoll) + " (Binary Search).</div>";
                }
            }
        } else {
            string lowerQ = toLowerString(trimString(searchQuery));
            int matches = 0;
            for (int i = 0; i < studentCount; i++) {
                if (toLowerString(names[i]).find(lowerQ) != string::npos) {
                    searchHtml += buildStudentDetailCard(
                        i, rollNos, names, departments, semesters, marks, gpas,
                        totalClasses, attendedClasses, assignIds, assignTitles,
                        assignMaxMarks, assignScores, assignCount
                    );
                    matches++;
                }
            }
            if (matches == 0) {
                searchHtml = "<div class='search-box'>No student found matching \""
                             + escapeHtml(searchQuery) + "\" (Linear Search).</div>";
            }
        }
    }

    // 4. Student Rows + Dropdown Options + Low Attendance Rows
    ostringstream studentRowsOss, studentOptsOss, lowAttOss;
    if (studentCount == 0) {
        studentRowsOss << "<tr><td colspan='9' class='empty-cell'>No students enrolled yet. Use the Add New Student form below.</td></tr>";
        studentOptsOss << "<option value=''>-- No students --</option>";
    } else {
        for (int i = 0; i < studentCount; i++) {
            float attPct = calculateAttendancePercent(totalClasses[i], attendedClasses[i]);
            bool isLowAtt = (totalClasses[i] > 0 && attPct < 75.0f);
            AcademicStanding st = getAcademicStanding(gpas[i]);

            studentRowsOss << "<tr>"
                           << "<td><strong>" << rollNos[i] << "</strong></td>"
                           << "<td>" << escapeHtml(names[i]) << "</td>"
                           << "<td>" << escapeHtml(departments[i]) << "</td>"
                           << "<td>" << semesters[i] << "</td>"
                           << "<td>"
                           << formatDecimal(marks[i][0], 0) << " / "
                           << formatDecimal(marks[i][1], 0) << " / "
                           << formatDecimal(marks[i][2], 0) << " / "
                           << formatDecimal(marks[i][3], 0) << " / "
                           << formatDecimal(marks[i][4], 0)
                           << "</td>"
                           << "<td><strong>" << formatDecimal(gpas[i], 2) << "</strong></td>"
                           << "<td>" << attendedClasses[i] << "/" << totalClasses[i]
                           << " (" << formatDecimal(attPct, 0) << "%)"
                           << (isLowAtt ? " <span class='badge badge-warning'>Low</span>" : "")
                           << "</td>"
                           << "<td><span class='badge " << standingBadgeClass(st) << "'>"
                           << standingToString(st) << "</span></td>"
                           << "<td class='actions-cell'>"
                           << "<form class='inline-form' action='/quick-attendance' method='POST'>"
                           << "<input type='hidden' name='rollNo' value='" << rollNos[i] << "'>"
                           << "<input type='hidden' name='present' value='1'>"
                           << "<button type='submit' class='btn btn-accent btn-sm'>+Present</button></form>"
                           << "<form class='inline-form' action='/quick-attendance' method='POST'>"
                           << "<input type='hidden' name='rollNo' value='" << rollNos[i] << "'>"
                           << "<input type='hidden' name='present' value='0'>"
                           << "<button type='submit' class='btn btn-secondary btn-sm'>+Absent</button></form>"
                           << "<form class='inline-form' action='/delete-student' method='POST'>"
                           << "<input type='hidden' name='rollNo' value='" << rollNos[i] << "'>"
                           << "<button type='submit' class='btn btn-danger btn-sm'>Delete</button></form>"
                           << "</td></tr>";

            studentOptsOss << "<option value='" << rollNos[i] << "'>"
                           << rollNos[i] << " - " << escapeHtml(names[i]) << "</option>";

            if (isLowAtt) {
                lowAttOss << "<tr>"
                          << "<td>" << rollNos[i] << "</td>"
                          << "<td>" << escapeHtml(names[i]) << "</td>"
                          << "<td>" << escapeHtml(departments[i]) << "</td>"
                          << "<td>" << attendedClasses[i] << " / " << totalClasses[i] << "</td>"
                          << "<td><span class='badge badge-danger'>"
                          << formatDecimal(attPct, 1) << "%</span></td>"
                          << "</tr>";
            }
        }
    }

    if (lowAttCount == 0) {
        lowAttOss << "<tr><td colspan='5' class='empty-cell'>All students meet the 75% attendance requirement.</td></tr>";
    }

    // 5. Assignment Rows + Options
    ostringstream assignRowsOss, assignOptsOss;
    if (assignCount == 0) {
        assignRowsOss << "<tr><td colspan='8' class='empty-cell'>No assignments given by teachers yet.</td></tr>";
        assignOptsOss << "<option value=''>-- No assignments --</option>";
    } else {
        for (int a = 0; a < assignCount; a++) {
            int gradedCount = 0;
            for (int s = 0; s < studentCount; s++) {
                if (assignScores[s][a] >= 0.0f) gradedCount++;
            }
            string statusCls = (assignStatus[a] == "Open") ? "badge-success" : "badge-danger";

            assignRowsOss << "<tr>"
                          << "<td><strong>" << assignIds[a] << "</strong></td>"
                          << "<td>" << escapeHtml(assignSubjects[a]) << "</td>"
                          << "<td>" << escapeHtml(assignTitles[a]) << "</td>"
                          << "<td>" << escapeHtml(assignDueDates[a]) << "</td>"
                          << "<td>" << assignMaxMarks[a] << "</td>"
                          << "<td><span class='badge " << statusCls << "'>"
                          << escapeHtml(assignStatus[a]) << "</span></td>"
                          << "<td>" << gradedCount << " / " << studentCount << "</td>"
                          << "<td class='actions-cell'>"
                          << "<form class='inline-form' action='/toggle-assignment' method='POST'>"
                          << "<input type='hidden' name='assignId' value='" << assignIds[a] << "'>"
                          << "<button type='submit' class='btn btn-secondary btn-sm'>"
                          << (assignStatus[a] == "Open" ? "Close" : "Reopen") << "</button></form>"
                          << "<form class='inline-form' action='/delete-assignment' method='POST'>"
                          << "<input type='hidden' name='assignId' value='" << assignIds[a] << "'>"
                          << "<button type='submit' class='btn btn-danger btn-sm'>Delete</button></form>"
                          << "</td></tr>";

            assignOptsOss << "<option value='" << assignIds[a] << "'>"
                          << "[ID " << assignIds[a] << "] " << escapeHtml(assignSubjects[a])
                          << " - " << escapeHtml(assignTitles[a])
                          << " (Max " << assignMaxMarks[a] << ")</option>";
        }
    }

    replaceAll(html, "{{STATUS_BANNER}}", bannerHtml);
    replaceAll(html, "{{STATS_CARDS}}", statsOss.str());
    replaceAll(html, "{{SEARCH_RESULTS}}", searchHtml);
    replaceAll(html, "{{STUDENT_ROWS}}", studentRowsOss.str());
    replaceAll(html, "{{STUDENT_OPTIONS}}", studentOptsOss.str());
    replaceAll(html, "{{ATTENDANCE_ALERT_ROWS}}", lowAttOss.str());
    replaceAll(html, "{{ASSIGNMENT_OPTIONS}}", assignOptsOss.str());
    replaceAll(html, "{{ASSIGNMENT_ROWS}}", assignRowsOss.str());

    return html;
}

// ============================================================================
// HTTP Response Helpers
// ============================================================================
void sendHttpResponse(SOCKET clientSocket, const string& statusLine,
                      const string& contentType, const string& body) {
    ostringstream oss;
    oss << "HTTP/1.1 " << statusLine << "\r\n"
        << "Content-Type: " << contentType << "\r\n"
        << "Content-Length: " << body.length() << "\r\n"
        << "Connection: close\r\n\r\n"
        << body;
    string response = oss.str();
    size_t totalSent = 0;
    while (totalSent < response.length()) {
        int sent = send(clientSocket, response.c_str() + totalSent,
                        static_cast<int>(response.length() - totalSent), 0);
        if (sent <= 0) break;
        totalSent += static_cast<size_t>(sent);
    }
}

void sendRedirect(SOCKET clientSocket, const string& msg, const string& type, const string& anchor) {
    string location = "/?msg=" + urlEncode(msg) + "&type=" + urlEncode(type) + anchor;
    ostringstream oss;
    oss << "HTTP/1.1 303 See Other\r\n"
        << "Location: " << location << "\r\n"
        << "Content-Length: 0\r\n"
        << "Connection: close\r\n\r\n";
    string response = oss.str();
    send(clientSocket, response.c_str(), static_cast<int>(response.length()), 0);
}

// ============================================================================
// Main Server Loop
// ============================================================================
void freeServerMemory(
    int* rollNos, string* names, string* departments, int* semesters,
    float (*marks)[MAX_SUBJECTS], float* gpas, int* totalClasses, int* attendedClasses,
    int* assignIds, string* assignSubjects, string* assignTitles,
    string* assignDueDates, int* assignMaxMarks, string* assignStatus,
    float (*assignScores)[MAX_ASSIGNMENTS]
) {
    delete[] rollNos;
    delete[] names;
    delete[] departments;
    delete[] semesters;
    delete[] marks;
    delete[] gpas;
    delete[] totalClasses;
    delete[] attendedClasses;
    delete[] assignIds;
    delete[] assignSubjects;
    delete[] assignTitles;
    delete[] assignDueDates;
    delete[] assignMaxMarks;
    delete[] assignStatus;
    delete[] assignScores;
}

int main() {
    // Heap-allocated parallel arrays (no struct, no vector, avoids stack overflow C6262)
    int* rollNos = new int[MAX_STUDENTS];
    string* names = new string[MAX_STUDENTS];
    string* departments = new string[MAX_STUDENTS];
    int* semesters = new int[MAX_STUDENTS];
    float (*marks)[MAX_SUBJECTS] = new float[MAX_STUDENTS][MAX_SUBJECTS];
    float* gpas = new float[MAX_STUDENTS];
    int* totalClasses = new int[MAX_STUDENTS];
    int* attendedClasses = new int[MAX_STUDENTS];
    int studentCount = 0;

    int* assignIds = new int[MAX_ASSIGNMENTS];
    string* assignSubjects = new string[MAX_ASSIGNMENTS];
    string* assignTitles = new string[MAX_ASSIGNMENTS];
    string* assignDueDates = new string[MAX_ASSIGNMENTS];
    int* assignMaxMarks = new int[MAX_ASSIGNMENTS];
    string* assignStatus = new string[MAX_ASSIGNMENTS];
    float (*assignScores)[MAX_ASSIGNMENTS] = new float[MAX_STUDENTS][MAX_ASSIGNMENTS];
    int assignCount = 0;

    loadStudentsFromFile(rollNos, names, departments, semesters, marks, gpas,
                         totalClasses, attendedClasses, studentCount);
    loadAssignmentsFromFile(assignIds, assignSubjects, assignTitles,
                            assignDueDates, assignMaxMarks, assignStatus, assignCount);
    loadSubmissionsFromFile(rollNos, studentCount, assignIds, assignCount, assignScores);

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "[Error] WSAStartup failed.\n";
        freeServerMemory(rollNos, names, departments, semesters, marks, gpas,
                         totalClasses, attendedClasses, assignIds, assignSubjects,
                         assignTitles, assignDueDates, assignMaxMarks, assignStatus,
                         assignScores);
        return 1;
    }

    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == INVALID_SOCKET) {
        cout << "[Error] Could not create socket.\n";
        WSACleanup();
        freeServerMemory(rollNos, names, departments, semesters, marks, gpas,
                         totalClasses, attendedClasses, assignIds, assignSubjects,
                         assignTitles, assignDueDates, assignMaxMarks, assignStatus,
                         assignScores);
        return 1;
    }

    int opt = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);
    serverAddr.sin_port = htons(PORT);

    if (bind(serverSocket, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        cout << "[Error] Could not bind to port " << PORT << ". Is another server running?\n";
        closesocket(serverSocket);
        WSACleanup();
        freeServerMemory(rollNos, names, departments, semesters, marks, gpas,
                         totalClasses, attendedClasses, assignIds, assignSubjects,
                         assignTitles, assignDueDates, assignMaxMarks, assignStatus,
                         assignScores);
        return 1;
    }

    if (listen(serverSocket, 10) == SOCKET_ERROR) {
        cout << "[Error] Listen failed.\n";
        closesocket(serverSocket);
        WSACleanup();
        freeServerMemory(rollNos, names, departments, semesters, marks, gpas,
                         totalClasses, attendedClasses, assignIds, assignSubjects,
                         assignTitles, assignDueDates, assignMaxMarks, assignStatus,
                         assignScores);
        return 1;
    }

    cout << "=========================================================\n";
    cout << " Student Management System - HTML/CSS Web Server Running\n";
    cout << " Open in browser: http://localhost:" << PORT << "\n";
    cout << " Loaded " << studentCount << " student(s) and " << assignCount << " assignment(s).\n";
    cout << " Press Ctrl+C in this window to stop the server.\n";
    cout << "=========================================================\n";

    while (true) {
        SOCKET clientSocket = accept(serverSocket, NULL, NULL);
        if (clientSocket == INVALID_SOCKET) continue;

        // Read HTTP headers + body completely
        string rawRequest;
        char buffer[4096];
        size_t headerEnd = string::npos;
        int contentLength = 0;

        while (true) {
            int bytes = recv(clientSocket, buffer, sizeof(buffer), 0);
            if (bytes <= 0) break;
            rawRequest.append(buffer, bytes);

            if (headerEnd == string::npos) {
                headerEnd = rawRequest.find("\r\n\r\n");
                if (headerEnd != string::npos) {
                    string lowerHeaders = toLowerString(rawRequest.substr(0, headerEnd));
                    size_t clPos = lowerHeaders.find("content-length:");
                    if (clPos != string::npos) {
                        size_t lineEnd = lowerHeaders.find("\r\n", clPos);
                        string clVal = trimString(lowerHeaders.substr(clPos + 15, lineEnd - (clPos + 15)));
                        try { contentLength = stoi(clVal); } catch (...) { contentLength = 0; }
                    }
                }
            }

            if (headerEnd != string::npos) {
                size_t bodyLen = rawRequest.length() - (headerEnd + 4);
                if (static_cast<int>(bodyLen) >= contentLength) {
                    break;
                }
            }
        }

        if (rawRequest.empty()) {
            closesocket(clientSocket);
            continue;
        }

        size_t firstLineEnd = rawRequest.find("\r\n");
        string requestLine = (firstLineEnd == string::npos) ? rawRequest : rawRequest.substr(0, firstLineEnd);
        istringstream reqStream(requestLine);
        string method, fullTarget;
        reqStream >> method >> fullTarget;

        string path = fullTarget;
        string queryStr = "";
        size_t qPos = fullTarget.find('?');
        if (qPos != string::npos) {
            path = fullTarget.substr(0, qPos);
            queryStr = fullTarget.substr(qPos + 1);
        }

        string body = "";
        if (headerEnd != string::npos && rawRequest.length() > headerEnd + 4) {
            body = rawRequest.substr(headerEnd + 4, static_cast<size_t>(contentLength));
        }

        string keys[MAX_PARAMS], vals[MAX_PARAMS];
        int paramCount = 0;

        if (method == "GET" && path == "/style.css") {
            string css = readTextFile("style.css");
            if (css.empty()) {
                sendHttpResponse(clientSocket, "404 Not Found", "text/plain", "style.css not found");
            } else {
                sendHttpResponse(clientSocket, "200 OK", "text/css; charset=utf-8", css);
            }
        } else if (method == "GET" && path == "/") {
            parseFormParams(queryStr, keys, vals, paramCount);
            string sortMode = getParam(keys, vals, paramCount, "sort");
            string searchType = getParam(keys, vals, paramCount, "searchType");
            string searchQuery = getParam(keys, vals, paramCount, "query");
            string msg = getParam(keys, vals, paramCount, "msg");
            string msgType = getParam(keys, vals, paramCount, "type");

            string page = renderDashboardPage(
                rollNos, names, departments, semesters, marks, gpas,
                totalClasses, attendedClasses, studentCount,
                assignIds, assignSubjects, assignTitles, assignDueDates,
                assignMaxMarks, assignStatus, assignScores, assignCount,
                sortMode, searchType, searchQuery, msg, msgType
            );
            sendHttpResponse(clientSocket, "200 OK", "text/html; charset=utf-8", page);
        } else if (method == "POST" && path == "/add-student") {
            parseFormParams(body, keys, vals, paramCount);
            int rNo = 0, sem = 0, totCls = 0, attCls = 0;
            float m[MAX_SUBJECTS];
            string name = sanitizePipe(getParam(keys, vals, paramCount, "name"));
            string dept = sanitizePipe(getParam(keys, vals, paramCount, "department"));

            bool valid = (studentCount < MAX_STUDENTS)
                && tryParseInt(getParam(keys, vals, paramCount, "rollNo"), 1000, 999999, rNo)
                && !name.empty() && !dept.empty()
                && tryParseInt(getParam(keys, vals, paramCount, "semester"), 1, 8, sem)
                && tryParseInt(getParam(keys, vals, paramCount, "totalClasses"), 0, 500, totCls)
                && tryParseInt(getParam(keys, vals, paramCount, "attendedClasses"), 0, totCls, attCls);

            for (int s = 0; s < MAX_SUBJECTS && valid; s++) {
                valid = tryParseFloat(getParam(keys, vals, paramCount, "m" + to_string(s)), 0.0f, 100.0f, m[s]);
            }

            if (studentCount >= MAX_STUDENTS) {
                sendRedirect(clientSocket, "Maximum student capacity reached.", "error", "");
            } else if (!valid) {
                sendRedirect(clientSocket, "Invalid student fields (check Roll No, marks 0-100, or attended <= total).", "error", "#add-student");
            } else if (findStudentIndexLinear(rollNos, studentCount, rNo) != -1) {
                sendRedirect(clientSocket, "Roll Number " + to_string(rNo) + " already exists.", "error", "#add-student");
            } else {
                rollNos[studentCount] = rNo;
                names[studentCount] = name;
                departments[studentCount] = dept;
                semesters[studentCount] = sem;
                for (int s = 0; s < MAX_SUBJECTS; s++) marks[studentCount][s] = m[s];
                gpas[studentCount] = calculateGPA(marks[studentCount], MAX_SUBJECTS);
                totalClasses[studentCount] = totCls;
                attendedClasses[studentCount] = attCls;
                for (int a = 0; a < assignCount; a++) assignScores[studentCount][a] = -1.0f;
                studentCount++;

                saveStudentsToFile(rollNos, names, departments, semesters, marks, gpas,
                                   totalClasses, attendedClasses, studentCount);
                sendRedirect(clientSocket, "Student " + name + " added (GPA " + formatDecimal(gpas[studentCount - 1], 2) + ").", "success", "#students-section");
            }
        } else if (method == "POST" && path == "/update-marks") {
            parseFormParams(body, keys, vals, paramCount);
            int rNo = 0;
            float m[MAX_SUBJECTS];
            bool valid = tryParseInt(getParam(keys, vals, paramCount, "rollNo"), 1000, 999999, rNo);
            for (int s = 0; s < MAX_SUBJECTS && valid; s++) {
                valid = tryParseFloat(getParam(keys, vals, paramCount, "m" + to_string(s)), 0.0f, 100.0f, m[s]);
            }
            int idx = valid ? findStudentIndexLinear(rollNos, studentCount, rNo) : -1;
            if (idx == -1) {
                sendRedirect(clientSocket, "Could not update marks: invalid student or marks.", "error", "#add-student");
            } else {
                for (int s = 0; s < MAX_SUBJECTS; s++) marks[idx][s] = m[s];
                gpas[idx] = calculateGPA(marks[idx], MAX_SUBJECTS);
                saveStudentsToFile(rollNos, names, departments, semesters, marks, gpas,
                                   totalClasses, attendedClasses, studentCount);
                sendRedirect(clientSocket, "Updated marks for " + names[idx] + " (New GPA: " + formatDecimal(gpas[idx], 2) + ").", "success", "#students-section");
            }
        } else if (method == "POST" && path == "/update-attendance") {
            parseFormParams(body, keys, vals, paramCount);
            int rNo = 0, totCls = 0, attCls = 0;
            bool valid = tryParseInt(getParam(keys, vals, paramCount, "rollNo"), 1000, 999999, rNo)
                && tryParseInt(getParam(keys, vals, paramCount, "totalClasses"), 0, 500, totCls)
                && tryParseInt(getParam(keys, vals, paramCount, "attendedClasses"), 0, totCls, attCls);
            int idx = valid ? findStudentIndexLinear(rollNos, studentCount, rNo) : -1;
            if (idx == -1) {
                sendRedirect(clientSocket, "Invalid attendance values (attended must be <= total).", "error", "#attendance-section");
            } else {
                totalClasses[idx] = totCls;
                attendedClasses[idx] = attCls;
                saveStudentsToFile(rollNos, names, departments, semesters, marks, gpas,
                                   totalClasses, attendedClasses, studentCount);
                sendRedirect(clientSocket, "Attendance updated for " + names[idx] + ".", "success", "#students-section");
            }
        } else if (method == "POST" && path == "/quick-attendance") {
            parseFormParams(body, keys, vals, paramCount);
            int rNo = 0, present = 0;
            bool valid = tryParseInt(getParam(keys, vals, paramCount, "rollNo"), 1000, 999999, rNo)
                && tryParseInt(getParam(keys, vals, paramCount, "present"), 0, 1, present);
            int idx = valid ? findStudentIndexLinear(rollNos, studentCount, rNo) : -1;
            if (idx == -1) {
                sendRedirect(clientSocket, "Student not found for attendance.", "error", "#students-section");
            } else {
                totalClasses[idx]++;
                if (present == 1) attendedClasses[idx]++;
                saveStudentsToFile(rollNos, names, departments, semesters, marks, gpas,
                                   totalClasses, attendedClasses, studentCount);
                sendRedirect(clientSocket, string(present == 1 ? "Marked Present" : "Marked Absent") + " for " + names[idx] + ".", "success", "#students-section");
            }
        } else if (method == "POST" && path == "/delete-student") {
            parseFormParams(body, keys, vals, paramCount);
            int rNo = 0;
            int idx = tryParseInt(getParam(keys, vals, paramCount, "rollNo"), 1000, 999999, rNo)
                ? findStudentIndexLinear(rollNos, studentCount, rNo) : -1;
            if (idx == -1) {
                sendRedirect(clientSocket, "Student not found.", "error", "#students-section");
            } else {
                string deletedName = names[idx];
                for (int i = idx; i < studentCount - 1; i++) {
                    rollNos[i] = rollNos[i + 1];
                    names[i] = names[i + 1];
                    departments[i] = departments[i + 1];
                    semesters[i] = semesters[i + 1];
                    gpas[i] = gpas[i + 1];
                    totalClasses[i] = totalClasses[i + 1];
                    attendedClasses[i] = attendedClasses[i + 1];
                    for (int s = 0; s < MAX_SUBJECTS; s++) marks[i][s] = marks[i + 1][s];
                    for (int a = 0; a < assignCount; a++) assignScores[i][a] = assignScores[i + 1][a];
                }
                studentCount--;
                saveStudentsToFile(rollNos, names, departments, semesters, marks, gpas,
                                   totalClasses, attendedClasses, studentCount);
                saveSubmissionsToFile(rollNos, studentCount, assignIds, assignCount, assignScores);
                sendRedirect(clientSocket, "Deleted student " + deletedName + ".", "info", "#students-section");
            }
        } else if (method == "POST" && path == "/add-assignment") {
            parseFormParams(body, keys, vals, paramCount);
            int aId = 0, maxM = 0;
            string subject = sanitizePipe(getParam(keys, vals, paramCount, "subject"));
            string title = sanitizePipe(getParam(keys, vals, paramCount, "title"));
            string due = sanitizePipe(getParam(keys, vals, paramCount, "dueDate"));
            bool valid = (assignCount < MAX_ASSIGNMENTS)
                && tryParseInt(getParam(keys, vals, paramCount, "assignId"), 1, 9999, aId)
                && tryParseInt(getParam(keys, vals, paramCount, "maxMarks"), 1, 100, maxM)
                && !subject.empty() && !title.empty() && !due.empty();

            if (assignCount >= MAX_ASSIGNMENTS) {
                sendRedirect(clientSocket, "Maximum assignment limit reached.", "error", "#assignments-section");
            } else if (!valid) {
                sendRedirect(clientSocket, "Invalid assignment fields.", "error", "#assignments-section");
            } else if (findAssignmentIndex(assignIds, assignCount, aId) != -1) {
                sendRedirect(clientSocket, "Assignment ID " + to_string(aId) + " already exists.", "error", "#assignments-section");
            } else {
                assignIds[assignCount] = aId;
                assignSubjects[assignCount] = subject;
                assignTitles[assignCount] = title;
                assignDueDates[assignCount] = due;
                assignMaxMarks[assignCount] = maxM;
                assignStatus[assignCount] = "Open";
                for (int s = 0; s < studentCount; s++) assignScores[s][assignCount] = -1.0f;
                assignCount++;

                saveAssignmentsToFile(assignIds, assignSubjects, assignTitles,
                                      assignDueDates, assignMaxMarks, assignStatus, assignCount);
                sendRedirect(clientSocket, "Assignment '" + title + "' posted by teacher.", "success", "#assignments-section");
            }
        } else if (method == "POST" && path == "/grade-assignment") {
            parseFormParams(body, keys, vals, paramCount);
            int aId = 0, rNo = 0;
            int aIdx = tryParseInt(getParam(keys, vals, paramCount, "assignId"), 1, 9999, aId)
                ? findAssignmentIndex(assignIds, assignCount, aId) : -1;
            int sIdx = tryParseInt(getParam(keys, vals, paramCount, "rollNo"), 1000, 999999, rNo)
                ? findStudentIndexLinear(rollNos, studentCount, rNo) : -1;
            float score = 0.0f;
            bool validScore = (aIdx != -1)
                && tryParseFloat(getParam(keys, vals, paramCount, "score"), 0.0f,
                                 static_cast<float>(assignMaxMarks[aIdx]), score);

            if (aIdx == -1 || sIdx == -1 || !validScore) {
                sendRedirect(clientSocket, "Invalid assignment grade (must be 0 to max marks).", "error", "#assignments-section");
            } else {
                assignScores[sIdx][aIdx] = score;
                saveSubmissionsToFile(rollNos, studentCount, assignIds, assignCount, assignScores);
                sendRedirect(clientSocket, "Recorded " + formatDecimal(score, 1) + "/" + to_string(assignMaxMarks[aIdx]) + " for " + names[sIdx] + ".", "success", "#assignments-section");
            }
        } else if (method == "POST" && path == "/toggle-assignment") {
            parseFormParams(body, keys, vals, paramCount);
            int aId = 0;
            int aIdx = tryParseInt(getParam(keys, vals, paramCount, "assignId"), 1, 9999, aId)
                ? findAssignmentIndex(assignIds, assignCount, aId) : -1;
            if (aIdx == -1) {
                sendRedirect(clientSocket, "Assignment not found.", "error", "#assignments-section");
            } else {
                assignStatus[aIdx] = (assignStatus[aIdx] == "Open") ? "Closed" : "Open";
                saveAssignmentsToFile(assignIds, assignSubjects, assignTitles,
                                      assignDueDates, assignMaxMarks, assignStatus, assignCount);
                sendRedirect(clientSocket, "Assignment status changed to " + assignStatus[aIdx] + ".", "info", "#assignments-section");
            }
        } else if (method == "POST" && path == "/delete-assignment") {
            parseFormParams(body, keys, vals, paramCount);
            int aId = 0;
            int aIdx = tryParseInt(getParam(keys, vals, paramCount, "assignId"), 1, 9999, aId)
                ? findAssignmentIndex(assignIds, assignCount, aId) : -1;
            if (aIdx == -1) {
                sendRedirect(clientSocket, "Assignment not found.", "error", "#assignments-section");
            } else {
                string deletedTitle = assignTitles[aIdx];
                for (int i = aIdx; i < assignCount - 1; i++) {
                    assignIds[i] = assignIds[i + 1];
                    assignSubjects[i] = assignSubjects[i + 1];
                    assignTitles[i] = assignTitles[i + 1];
                    assignDueDates[i] = assignDueDates[i + 1];
                    assignMaxMarks[i] = assignMaxMarks[i + 1];
                    assignStatus[i] = assignStatus[i + 1];
                    for (int s = 0; s < studentCount; s++) {
                        assignScores[s][i] = assignScores[s][i + 1];
                    }
                }
                assignCount--;
                saveAssignmentsToFile(assignIds, assignSubjects, assignTitles,
                                      assignDueDates, assignMaxMarks, assignStatus, assignCount);
                saveSubmissionsToFile(rollNos, studentCount, assignIds, assignCount, assignScores);
                sendRedirect(clientSocket, "Deleted assignment '" + deletedTitle + "'.", "info", "#assignments-section");
            }
        } else {
            sendHttpResponse(clientSocket, "404 Not Found", "text/plain", "404 - Route Not Found");
        }

        closesocket(clientSocket);
    }

    closesocket(serverSocket);
    WSACleanup();
    freeServerMemory(rollNos, names, departments, semesters, marks, gpas,
                     totalClasses, attendedClasses, assignIds, assignSubjects,
                     assignTitles, assignDueDates, assignMaxMarks, assignStatus,
                     assignScores);
    return 0;
}

