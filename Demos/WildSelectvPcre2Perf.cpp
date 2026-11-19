// C++ performance comparison: WildSelect() vs. pcre2, for UTF-8.
//
// Certain functions in this file comprise machine-generated code and are 
// described as such in the relevant comments.  All other code in this file 
// is copyright 2026 Kirk J Krauss and is a Derivative Work based on material 
// that is copyright 2025 Kirk J Krauss and available at
//
//     https://developforperformance.com/MatchingWildcardsInGoSwiftAndCpp.html
// 
// Licensed under the Apache License, Version 2.0 (the "License"); you may not 
// use this file except in compliance with the License.  You may obtain a copy 
// of the License at
// 
//     https://www.apache.org/licenses/LICENSE-2.0
// 
// Unless required by applicable law or agreed to in writing, software 
// distributed under the License is distributed on an "AS IS" BASIS, WITHOUT 
// WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the 
// License for the specific language governing permissions and limitations 
// under the License.
//
#if defined(_WIN32)
#include <windows.h>
#endif

// For file system access:
#include <iostream>
#include <fstream>
#include <filesystem>

// For pcre2:
#define PCRE2_STATIC
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#include <string>

// For FastUtf8:
#include "../fastutf8.h"
using namespace FastUtf8;

// Loads UTF-8 content from the given file on disk.
//
uint8_t * LoadContent(const char *pszContentFileName)
{
   uint8_t          *pBuffer = nullptr;
   std::streamsize  sizeContent = 0;

   // Open the file and position the read pointer to its end, to get its size.
   std::ifstream stream(pszContentFileName, std::ios::binary | std::ios::ate);

   if (stream.is_open())
   {
      sizeContent = stream.tellg();       // Get the file size.
      stream.seekg(0, std::ios::beg);     // Reset the read pointer.

     // Allocate a buffer sufficient for the whole file.
     pBuffer = new(std::nothrow) uint8_t[1 + sizeContent];

      if (pBuffer)                        // Got an allocated buffer?
      {
         // Read the file into the buffer.
         if (stream.read(reinterpret_cast<char *> (pBuffer), sizeContent))
         {
            pBuffer[sizeContent] = '\0';  // Add a terminating null.
         }
         else
         {
            delete[] pBuffer;
            pBuffer = nullptr;
         }
      }
   }

   return pBuffer;
}

// This demo accepts a buffer comprising mixed-case Russian surnames, birth 
// dates, and birth places (районы or districts), organized by generation, in 
// XML format.  Within entries corresponding to the silent generation, it 
// selects all case-insensitive matches on a specific район (Московская) and 
// outputs the corresponding surnames and birth dates.
//
// The buffer is populated in main() from the TwentiethCenturyRu.xml file 
// that accompanies this demo.
//
int FastUtf8XMLDemo(uint8_t *pBuffer)
{
   FastUtf8::Uniseries sSurname;         // Name to be extracted from XML.
   uint8_t *puzSurname, *puzSurnameEnd;  // Content range comprising the name.
   FastUtf8::Uniseries sDOB;             // Date of birth to be extracted.
   uint8_t *puzDOB, *puzDOBEnd;          // Range comprising the date of birth.
   uint8_t *puzMatch;                    // First match on the overall pattern.

   if (!pBuffer)
   {
      std::cout << "Could not load TwentiethCenturyRu.xml" << std::endl;
      return 1;
   }

   // When the buffer is wrapped in a Uniseries object, it gets deallocated 
   // when the object is destroyed, unless bDeallocOnDestruct is false.
   FastUtf8::Uniseries sXML = FastUtf8::Uniseries(pBuffer, 
                  /* bWrapBuffer = */ true, /* bDeallocOnDestruct = */ false);

   // The Moscow district is lowercased here but mixed case in the XML file.
   uint8_t puzRaion[40] = "московская";

   // Begin the selective targeted wildcard search at the top of the content.
   uint8_t *pTopOfXML = sXML.getLength() ? sXML.getContent() : nullptr;

   if (!pTopOfXML)
   {
      std::cout << "No content found in TwentiethCenturyRu.xml" << std::endl;
      return 1;
   }

   // Prepare a wildcarded search pattern to find молчаливое generation 
   // authors whose birth район can be filled in.
   FastUtf8::Uniseries sBeginPattern(
    "<поколение>*<молчаливое>*<запись>*<фамилия>*</фамилия>*<рождения>*</рождения>*<район>");
   FastUtf8::Uniseries sEndPattern(
    "</район>*</запись>*</молчаливое>*</поколение>");

   // Set the nesting level at which to seek matches within the loaded XML 
   // content.  The zeroth nesting level is outside of any tags.  Accordingly, 
   // the first (number 1) '*' wildcard is between "<поколение>" and 
   // "<молчаливое>".
   const int iLevel = 3;

   // The count of '*' wildcards restarts within the central portion of the 
   // search pattern.  There, the zeroth '*' wildcard gets matched to the 
   // zeroth array element.  We choose ordinals for matches on the 3rd and 5th 
   // '*' wildcards (zero-based) within the overall pattern.
   const int iSurnameMatch = 3 - iLevel;  // Choose the '*' within surname tags
   const int iDOBMatch = 5 - iLevel;      // Choose the '*' within dob tags

   // Prepare an empty result set, to be ordered by surname.
   const std::size_t iOrderBy = static_cast<std::size_t> (iSurnameMatch);
   FastUtf8::MatchComparator fComparator(iOrderBy);
   FastUtf8::ResultSet fResultSet(fComparator);

   // Set the authors' birth район to matche "московская".
   FastUtf8::Uniseries sPattern = sBeginPattern;
   sPattern += puzRaion;
   sPattern += sEndPattern;

   // Retrieve matches on the '*' wildcards in the search pattern.
   puzMatch = sXML.casepSelectWild(&fResultSet, sPattern, iLevel, pTopOfXML);

   if (!puzMatch)
   {
      std::cout << "No match found for pattern containing район " << puzRaion;
      std::cout << " in TwentiethCenturyRu.xml" << std::endl;
      return 1;
   }

   std::cout << "Searched TwentiethCenturyRu.xml for район " << puzRaion;

   for (const FastUtf8::MatchVector& fVector : fResultSet)
   {
      puzSurname = fVector.matches[iSurnameMatch].pBegin;
      puzSurnameEnd = fVector.matches[iSurnameMatch].pEnd;
      puzDOB = fVector.matches[iDOBMatch].pBegin;
      puzDOBEnd = fVector.matches[iDOBMatch].pEnd;

      // Construct a Uniseries from the content between the pointers.
      if (puzSurname)
      {
         sSurname.fromSlice(puzSurname, puzSurnameEnd);

         if (puzDOB)
         {
            sDOB.fromSlice(puzDOB, puzDOBEnd);
         }
      }
      else
      {
         sSurname = "No match found for ";
         sSurname += puzRaion;
         break;
      }

      std::cout << std::endl << "   Находка: " << sSurname;

      if (sDOB.getLength())
      {
         std::cout << " \t  рождения:" << sDOB;
      }

      std::cout << std::endl;
   }

   std::cout << std::endl;
   return 0;
}

// This code is similar to the FastUtf8::Uniseries Russian demo above, but it 
// sends no output to the console.
int FastUtf8XMLMute(uint8_t *pBuffer)
{
   FastUtf8::Uniseries sSurname;         // Name to be extracted from XML.
   uint8_t *puzSurname, *puzSurnameEnd;  // Content range comprising the name.
   FastUtf8::Uniseries sDOB;             // Date of birth to be extracted.
   uint8_t *puzDOB, *puzDOBEnd;          // Range comprising the date of birth.
   uint8_t *puzMatch;                    // First match on the overall pattern.

   if (!pBuffer)
   {
      return 1;
   }

   // When the buffer is wrapped in a Uniseries object, it gets deallocated 
   // when the object is destroyed, unless bDeallocOnDestruct is false.
   FastUtf8::Uniseries sXML = FastUtf8::Uniseries(pBuffer, 
                  /* bWrapBuffer = */ true, /* bDeallocOnDestruct = */ false);

   // The Moscow district is lowercased here but mixed case in the XML file.
   uint8_t puzRaion[40] = "московская";

   // Begin the selective targeted wildcard search at the top of the content.
   uint8_t *pTopOfXML = sXML.getLength() ? sXML.getContent() : nullptr;

   if (!pTopOfXML)
   {
      return 1;
   }

   // Prepare a wildcarded search pattern to find молчаливое generation 
   // authors whose birth район can be filled in.
   FastUtf8::Uniseries sBeginPattern(
    "<поколение>*<молчаливое>*<запись>*<фамилия>*</фамилия>*<рождения>*</рождения>*<район>");
   FastUtf8::Uniseries sEndPattern(
    "</район>*</запись>*</молчаливое>*</поколение>");

   // Set the nesting level at which to seek matches within the loaded XML 
   // content.  The zeroth nesting level is outside of any tags.  Accordingly, 
   // the first (number 1) '*' wildcard is between "<поколение>" and 
   // "<молчаливое>".
   const int iLevel = 3;

   // The count of '*' wildcards restarts within the central portion of the 
   // search pattern.  There, the zeroth '*' wildcard gets matched to the 
   // zeroth array element.  We choose ordinals for matches on the 3rd and 5th 
   // '*' wildcards (zero-based) within the overall pattern.
   const int iSurnameMatch = 3 - iLevel;  // Choose the '*' within surname tags
   const int iDOBMatch = 5 - iLevel;      // Choose the '*' within dob tags

   // Prepare an empty result set, to be ordered by surname.
   const std::size_t iOrderBy = static_cast<std::size_t> (iSurnameMatch);
   FastUtf8::MatchComparator fComparator(iOrderBy);
   FastUtf8::ResultSet fResultSet(fComparator);

   // Set the authors' birth район to matche "московская".
   FastUtf8::Uniseries sPattern = sBeginPattern;
   sPattern += puzRaion;
   sPattern += sEndPattern;

   // Retrieve matches on the '*' wildcards in the search pattern.
   puzMatch = sXML.casepSelectWild(&fResultSet, sPattern, iLevel, pTopOfXML);

   if (!puzMatch)
   {
      return 1;
   }

   for (const FastUtf8::MatchVector& fVector : fResultSet)
   {
      puzSurname = fVector.matches[iSurnameMatch].pBegin;
      puzSurnameEnd = fVector.matches[iSurnameMatch].pEnd;
      puzDOB = fVector.matches[iDOBMatch].pBegin;
      puzDOBEnd = fVector.matches[iDOBMatch].pEnd;

      // Construct a Uniseries from the content between the pointers.
      if (puzSurname)
      {
         sSurname.fromSlice(puzSurname, puzSurnameEnd);

         if (puzDOB)
         {
            sDOB.fromSlice(puzDOB, puzDOBEnd);
         }
      }
      else
      {
         sSurname = "No match found for ";
         sSurname += puzRaion;
         break;
      }

      // Getting output involves walking the two uniseries, so a walk can be 
	  // included as part of a realistic performance comparison.  This is 
	  // where the "unmuted" demo outputs them.
      if (sSurname == sDOB)
      {
         return 1;
      }
   }

   return 0;
}

// The code within the following two functions, along with the "Key 
// Implementation Details" text, **** was generated by Google on November 11, 
// 2026, in response to a series of queries related to applying the pcre2 
// regular expression library to content in the TwentiethCenturyRu.xml file 
// previously published in connection with the JsonAndXmlDemo.cpp 
// demonstration program for FastUtf8's wild select functionality.
//
// Key Implementation Details
//
//• Cyrillic Case-Insensitivity (PCRE2_UTF | PCRE2_UCP): By default, PCRE2 
//  only applies (?i) case-folding to ASCII characters. Passing PCRE2_UCP 
//  tells the engine to use Unicode Character Properties, enabling case-
//  insensitive matching for Cyrillic tags (<РАЙОН>, <Фамилия>) and values 
//  (московская, МОСКОВСКАЯ).
// • Hierarchy Enforcement (\K and \G):
//    • On the first match, the engine finds <поколение>, ensures it doesn't 
//      close before reaching <молчаливое>, and uses \K to reset the start of 
//      the reported match right after <молчаливое>.
//    • On subsequent loop iterations, \G(?!\A) anchors the search directly to 
//      the end of the previous </запись> match. Combined with 
//      (?:(?!</молчаливое>).)*?, it guarantees the engine never bleeds 
//      outside of <молчаливое> or into sibling blocks like <последнее>.
// • Tag-Order Independence ((?=...)): Using positive lookaheads bounded by 
//   (?!/?запись>) allows <фамилия>, <рождения>, and <район> to appear in any 
//   order inside <запись> without accidentally reading tags from a 
//   neighboring <запись> block.
// (Note: While regex works well for structured, predictable snippets like 
// this, consider using a dedicated XML parser like pugixml or tinyxml2 if 
// your production XML includes nested tags with identical names, XML 
// comments, or CDATA sections.)
//
std::string get_named_group(pcre2_match_data* match_data, const char* name) {
    char *substring_start = nullptr;
    PCRE2_SIZE substring_length = 0;

    int rc = pcre2_substring_get_byname(
        match_data,
        reinterpret_cast<PCRE2_SPTR>(name),
        reinterpret_cast<PCRE2_UCHAR8 **>(&substring_start),
        &substring_length
    );

    if (rc < 0) return "";

    std::string result(reinterpret_cast<const char*>(substring_start), substring_length);
    pcre2_substring_free(reinterpret_cast<PCRE2_UCHAR8 *>(substring_start));
    return result;
}

int PCRE2Utf8XMLDemo(uint8_t *pBuffer)
{
   std::string xml(reinterpret_cast<const char *> (pBuffer));

   std::string pattern = u8R"((?is)(?:<поколение>(?:(?!</поколение>).)*?<молчаливое>\K|\G(?!\A))(?:(?!</молчаливое>).)*?<запись>(?=[^<]*(?:<(?!/?запись>)[^<]*)*?<район>\s*Московская\s*</район>)(?=[^<]*(?:<(?!/?запись>)[^<]*)*?<фамилия>(?<surname>[^<]*)</фамилия>)(?=[^<]*(?:<(?!/?запись>)[^<]*)*?<рождения>(?<dob>[^<]*)</рождения>)(?:(?!</запись>).)*?</запись>)";

   int errornumber;
   PCRE2_SIZE erroroffset;

   pcre2_code* re = pcre2_compile(
        reinterpret_cast<PCRE2_SPTR>(pattern.c_str()),
        PCRE2_ZERO_TERMINATED,
        PCRE2_UTF | PCRE2_UCP,
        &errornumber,
        &erroroffset,
        nullptr
   );

   if (re == nullptr) {
        PCRE2_UCHAR buffer[256];
        pcre2_get_error_message(errornumber, buffer, sizeof(buffer));
        std::cerr << "PCRE2 compilation failed at offset " << erroroffset << ": " << buffer << "\n";
        return 1;
   }

   pcre2_match_data* match_data = pcre2_match_data_create_from_pattern(re, nullptr);
   PCRE2_SPTR subject = reinterpret_cast<PCRE2_SPTR>(xml.c_str());
   PCRE2_SIZE subject_length = xml.size();
   PCRE2_SIZE start_offset = 0;

   while (start_offset < subject_length) {
      int rc = pcre2_match(
            re,
            subject,
            subject_length,
            start_offset,
            0,
            match_data,
            nullptr
      );

      if (rc < 0) {
         if (rc != PCRE2_ERROR_NOMATCH) {
            std::cerr << "Matching error: " << rc << "\n";
         }
         break;
      }

      std::string surname = get_named_group(match_data, "surname");
      std::string dob = get_named_group(match_data, "dob");

      std::cout << "Фамилия: " << surname << " | Рождения: " << dob << "\n";

      PCRE2_SIZE* ovector = pcre2_get_ovector_pointer(match_data);
      start_offset = ovector[1]; // End offset of the current full match
   }

   pcre2_match_data_free(match_data);
   pcre2_code_free(re);

   return 0;
}

// This code is similar to the machine-generated pcre2 demo, but it sends no 
// output to the console.
int PCRE2Utf8XMLMute(uint8_t *pBuffer)
{
   std::string xml(reinterpret_cast<const char *> (pBuffer));

   std::string pattern = u8R"((?is)(?:<поколение>(?:(?!</поколение>).)*?<молчаливое>\K|\G(?!\A))(?:(?!</молчаливое>).)*?<запись>(?=[^<]*(?:<(?!/?запись>)[^<]*)*?<район>\s*Московская\s*</район>)(?=[^<]*(?:<(?!/?запись>)[^<]*)*?<фамилия>(?<surname>[^<]*)</фамилия>)(?=[^<]*(?:<(?!/?запись>)[^<]*)*?<рождения>(?<dob>[^<]*)</рождения>)(?:(?!</запись>).)*?</запись>)";

   int errornumber;
   PCRE2_SIZE erroroffset;

   pcre2_code* re = pcre2_compile(
        reinterpret_cast<PCRE2_SPTR>(pattern.c_str()),
        PCRE2_ZERO_TERMINATED,
        PCRE2_UTF | PCRE2_UCP,
        &errornumber,
        &erroroffset,
        nullptr
   );

   if (re == nullptr) {
        PCRE2_UCHAR buffer[256];
        pcre2_get_error_message(errornumber, buffer, sizeof(buffer));
        std::cerr << "PCRE2 compilation failed at offset " << erroroffset << ": " << buffer << "\n";
        return 1;
   }

   pcre2_match_data* match_data = pcre2_match_data_create_from_pattern(re, nullptr);
   PCRE2_SPTR subject = reinterpret_cast<PCRE2_SPTR>(xml.c_str());
   PCRE2_SIZE subject_length = xml.size();
   PCRE2_SIZE start_offset = 0;

   while (start_offset < subject_length) {
      int rc = pcre2_match(
            re,
            subject,
            subject_length,
            start_offset,
            0,
            match_data,
            nullptr
      );

      if (rc < 0) {
         if (rc != PCRE2_ERROR_NOMATCH) {
            std::cerr << "Matching error: " << rc << "\n";
         }
         break;
      }

      std::string surname = get_named_group(match_data, "surname");
      std::string dob = get_named_group(match_data, "dob");

      // Getting output involves walking the strings, so a walk can be 
	  // included as part of a realistic performance comparison.  This is 
	  // where the machine-generated code outputs the two strings.
      if (surname == dob) {
         break;
      }

      PCRE2_SIZE* ovector = pcre2_get_ovector_pointer(match_data);
      start_offset = ovector[1]; // End offset of the current full match
   }

   pcre2_match_data_free(match_data);
   pcre2_code_free(re);

   return 0;
}

int FastUtf8vPCRE2PerfDemo(uint8_t *pBuffer, int iReps)
{
   const double fBase = 10.0;
   const double fExpNanoseconds = 9.0;
   const double fExpMilliseconds = 3.0;
   std::chrono::time_point<std::chrono::high_resolution_clock> timeStart;
   std::chrono::time_point<std::chrono::high_resolution_clock> timeFinish;
   uint64_t     uTime;
   double       fTime;
   float        fTimeInSeconds;
   int          nReps = iReps;

   timeStart = std::chrono::high_resolution_clock::now();

   while (nReps--)
   {
      if (PCRE2Utf8XMLMute(pBuffer))
      {
         return 1;
      }
   }

   timeFinish = std::chrono::high_resolution_clock::now();
   uTime = (std::chrono::duration_cast<std::chrono::nanoseconds>(
                      timeFinish - timeStart)).count();

   // Represent the timing in seconds, to millisecond precision.
   fTime = (static_cast<double> ((uTime) /
                      pow(fBase, fExpNanoseconds)) * pow(fBase, fExpMilliseconds));
   fTimeInSeconds = (static_cast<float> (fTime / 1000));
   printf(
     "PCRE2 muted demo, with %d reps:\n     %.3f seconds\n\n", 
                      iReps, fTimeInSeconds);
   nReps = iReps;
   timeStart = std::chrono::high_resolution_clock::now();

   while (nReps--)
   {
      if (FastUtf8XMLMute(pBuffer))
      {
         return 1;
      }
   }

   timeFinish = std::chrono::high_resolution_clock::now();
   uTime = (std::chrono::duration_cast<std::chrono::nanoseconds>(
                      timeFinish - timeStart)).count();

   // Represent the timing in seconds, to millisecond precision.
   fTime = (static_cast<double> ((uTime) /
                      pow(fBase, fExpNanoseconds)) * pow(fBase, fExpMilliseconds));
   fTimeInSeconds = (static_cast<float> (fTime / 1000));
   printf(
     "FastUtf8::Uniseries muted demo, with %d reps:\n     %.3f seconds\n", 
                      iReps, fTimeInSeconds);

   return 0;
}

// Entry point for demo.
int main(int argc, char **argv)
{
   int  iRepetitions, iRetVal;
   int  iPart = 0;
   bool bComparePerformance = true;

   // Load a sample XML file that contains mixed-case Russian text.
   uint8_t *pBuffer = LoadContent("TwentiethCenturyRu.xml");

#if defined(_WIN32)
   // Set Windows console output code page to UTF-8 so Cyrillic renders properly
   SetConsoleOutputCP(CP_UTF8);
   SetConsoleCP(CP_UTF8);
#endif

   // Get performance comparison results against standard library ASCII 
   // string functions?
   if (argc > 1 && (argv[1][0] == 'w' || 
                    argv[1][0] == 'p' || 
                    argv[1][0] == 'c'))
   {
      bComparePerformance = true;

      // How many times to repeat tests, for function time accumulation?
      if (argc > 2)
      {
         iRepetitions = atoi(argv[2]);
      }
      else
      {
         iRepetitions = 1000000;
      }
   }   
   else
   {
      bComparePerformance = false;
      iRepetitions = 0;
   }

   std::cout << "Demo of FastUtf8::Uniseries class's hierarchical content selection via wildcards" << std::endl;

   // Demo of FastUtf8::Uniseries operations in place of std::string.
   ++iPart;
   std::cout << std::endl << "Part " << iPart << std::endl;
   std::cout << "FastUtf8::Uniseries demo (UTF-8)" << std::endl << std::endl;
   iRetVal &= FastUtf8XMLDemo(pBuffer);

   std::cout << "Demo of hierarchical content selection using pcre2 regular expression library" << std::endl;

   // Demo of fundamental std::string operations.
   ++iPart;
   std::cout << std::endl << "Part " << iPart << std::endl;
   std::cout << "PCRE2 demo (UTF-8)" << std::endl << std::endl;
   iRetVal &= PCRE2Utf8XMLDemo(pBuffer);

   // Demo of performance timings compared with the std::string class.
   if (bComparePerformance)
   {
      ++iPart;
      std::cout << std::endl << "Part " << iPart << std::endl;
      std::cout << "Performance demo: FastUtf8::Uniseries vs. PCRE2" << 
         std::endl << std::endl;
      iRetVal &= FastUtf8vPCRE2PerfDemo(pBuffer, iRepetitions);
   }

   return iRetVal;
}