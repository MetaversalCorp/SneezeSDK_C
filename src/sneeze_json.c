// Copyright 2026 Metaversal Corporation
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <stdlib.h>
#include <string.h>

#include "sneeze_json.h"

// ---------------------------------------------------------------------------
// A read cursor over the source text, and a growable UTF-8 string builder for
// decoding string escapes.
// ---------------------------------------------------------------------------

typedef struct tagCURSOR
{
   const char*                                              s;
   size_t                                                   nPos;
   size_t                                                   nLen;
}
CURSOR;

typedef struct tagSTRBUILD
{
   char*                                                    aByte;
   size_t                                                   nLength;
   size_t                                                   nCapacity;
}
STRBUILD;

static SNEEZE_JSON* Parse_Value  (CURSOR* pCursor);
static SNEEZE_JSON* Parse_Object (CURSOR* pCursor);
static SNEEZE_JSON* Parse_Array  (CURSOR* pCursor);

static void Strbuild_Init (STRBUILD* pBuild)
{
   pBuild->aByte     = NULL;
   pBuild->nLength   = 0;
   pBuild->nCapacity = 0;
}

static void Strbuild_Free (STRBUILD* pBuild)
{
   free (pBuild->aByte);
   pBuild->aByte     = NULL;
   pBuild->nLength   = 0;
   pBuild->nCapacity = 0;
}

static bool Strbuild_Reserve (STRBUILD* pBuild, size_t nExtra)
{
   bool bResult = true;

   if (pBuild->nLength + nExtra > pBuild->nCapacity)
   {
      size_t nNew  = (pBuild->nCapacity == 0) ? 32 : pBuild->nCapacity * 2;
      char*  aNew  = NULL;

      while (nNew < pBuild->nLength + nExtra)
      {
         nNew *= 2;
      }

      aNew = (char*) realloc (pBuild->aByte, nNew);

      if (aNew != NULL)
      {
         pBuild->aByte     = aNew;
         pBuild->nCapacity = nNew;
      }
      else
      {
         bResult = false;
      }
   }

   return bResult;
}

static bool Strbuild_Push (STRBUILD* pBuild, char cByte)
{
   bool bResult = false;

   if (Strbuild_Reserve (pBuild, 1))
   {
      pBuild->aByte[pBuild->nLength] = cByte;
      pBuild->nLength++;
      bResult = true;
   }

   return bResult;
}

// Append one Unicode scalar as UTF-8.
static bool Strbuild_Push_Utf8 (STRBUILD* pBuild, uint32_t dwCode)
{
   bool bResult = true;

   if (dwCode < 0x80)
   {
      bResult = Strbuild_Push (pBuild, (char) dwCode);
   }
   else if (dwCode < 0x800)
   {
      bResult =             Strbuild_Push (pBuild, (char) (0xC0 | (dwCode >> 6)));
      bResult = bResult  &&  Strbuild_Push (pBuild, (char) (0x80 | (dwCode & 0x3F)));
   }
   else if (dwCode < 0x10000)
   {
      bResult =             Strbuild_Push (pBuild, (char) (0xE0 | (dwCode >> 12)));
      bResult = bResult  &&  Strbuild_Push (pBuild, (char) (0x80 | ((dwCode >> 6) & 0x3F)));
      bResult = bResult  &&  Strbuild_Push (pBuild, (char) (0x80 | (dwCode & 0x3F)));
   }
   else
   {
      bResult =             Strbuild_Push (pBuild, (char) (0xF0 | (dwCode >> 18)));
      bResult = bResult  &&  Strbuild_Push (pBuild, (char) (0x80 | ((dwCode >> 12) & 0x3F)));
      bResult = bResult  &&  Strbuild_Push (pBuild, (char) (0x80 | ((dwCode >> 6) & 0x3F)));
      bResult = bResult  &&  Strbuild_Push (pBuild, (char) (0x80 | (dwCode & 0x3F)));
   }

   return bResult;
}

// ---------------------------------------------------------------------------
// Lexing helpers.
// ---------------------------------------------------------------------------

static void Skip_Whitespace (CURSOR* pCursor)
{
   bool bDone = false;

   while ((!bDone)  &&  (pCursor->nPos < pCursor->nLen))
   {
      char cByte = pCursor->s[pCursor->nPos];

      if ((cByte == ' ')  ||  (cByte == '\t')  ||  (cByte == '\n')  ||  (cByte == '\r'))
      {
         pCursor->nPos++;
      }
      else
      {
         bDone = true;
      }
   }
}

// Read exactly four hex digits into *pdwOut, advancing the cursor. False (no
// advance) if fewer than four hex digits are present.
static bool Json_Hex4 (CURSOR* pCursor, uint32_t* pdwOut)
{
   bool     bResult = false;
   uint32_t dwValue = 0;

   if (pCursor->nPos + 4 <= pCursor->nLen)
   {
      int nIz = 0;

      bResult = true;

      while ((nIz < 4)  &&  bResult)
      {
         char     cByte  = pCursor->s[pCursor->nPos + (size_t) nIz];
         uint32_t dwHalf = 0;

         if ((cByte >= '0')  &&  (cByte <= '9'))
         {
            dwHalf = (uint32_t) (cByte - '0');
         }
         else if ((cByte >= 'a')  &&  (cByte <= 'f'))
         {
            dwHalf = (uint32_t) (cByte - 'a' + 10);
         }
         else if ((cByte >= 'A')  &&  (cByte <= 'F'))
         {
            dwHalf = (uint32_t) (cByte - 'A' + 10);
         }
         else
         {
            bResult = false;
         }

         if (bResult)
         {
            dwValue = (dwValue << 4) | dwHalf;
            nIz++;
         }
      }

      if (bResult)
      {
         pCursor->nPos += 4;
         *pdwOut        = dwValue;
      }
   }

   return bResult;
}

static SNEEZE_JSON* Node_New (int eType)
{
   SNEEZE_JSON* pNode = (SNEEZE_JSON*) calloc (1, sizeof (SNEEZE_JSON));

   if (pNode != NULL)
   {
      pNode->eType = eType;
   }

   return pNode;
}

// ---------------------------------------------------------------------------
// String parsing (shared by string values and object member keys). Returns an
// owned, NUL-terminated, escape-decoded copy, or NULL on malformed input.
// ---------------------------------------------------------------------------

static char* Parse_String_Raw (CURSOR* pCursor)
{
   char*    sResult = NULL;
   STRBUILD Build;
   bool     bValid  = true;
   bool     bDone   = false;

   Strbuild_Init (&Build);

   if ((pCursor->nPos < pCursor->nLen)  &&  (pCursor->s[pCursor->nPos] == '"'))
   {
      pCursor->nPos++;                                      // opening quote

      while (bValid  &&  (!bDone)  &&  (pCursor->nPos < pCursor->nLen))
      {
         char cByte = pCursor->s[pCursor->nPos];

         pCursor->nPos++;

         if (cByte == '"')
         {
            bDone = true;
         }
         else if (cByte == '\\')
         {
            if (pCursor->nPos < pCursor->nLen)
            {
               char cEscape = pCursor->s[pCursor->nPos];

               pCursor->nPos++;

               if      (cEscape == '"')  { bValid = Strbuild_Push (&Build, '"'); }
               else if (cEscape == '\\') { bValid = Strbuild_Push (&Build, '\\'); }
               else if (cEscape == '/')  { bValid = Strbuild_Push (&Build, '/'); }
               else if (cEscape == 'b')  { bValid = Strbuild_Push (&Build, '\b'); }
               else if (cEscape == 'f')  { bValid = Strbuild_Push (&Build, '\f'); }
               else if (cEscape == 'n')  { bValid = Strbuild_Push (&Build, '\n'); }
               else if (cEscape == 'r')  { bValid = Strbuild_Push (&Build, '\r'); }
               else if (cEscape == 't')  { bValid = Strbuild_Push (&Build, '\t'); }
               else if (cEscape == 'u')
               {
                  uint32_t dwCode = 0;

                  if (Json_Hex4 (pCursor, &dwCode))
                  {
                     if ((dwCode >= 0xD800)  &&  (dwCode <= 0xDBFF))
                     {
                        // High surrogate; combine with a following low surrogate
                        // if one is there, else emit the code unit alone.
                        bool bPaired = false;

                        if ((pCursor->nPos + 1 < pCursor->nLen)  &&  (pCursor->s[pCursor->nPos] == '\\')  &&  (pCursor->s[pCursor->nPos + 1] == 'u'))
                        {
                           size_t   nSave = pCursor->nPos;
                           uint32_t dwLow = 0;

                           pCursor->nPos += 2;

                           if (Json_Hex4 (pCursor, &dwLow)  &&  (dwLow >= 0xDC00)  &&  (dwLow <= 0xDFFF))
                           {
                              uint32_t dwFull = 0x10000 + (((dwCode - 0xD800) << 10) | (dwLow - 0xDC00));

                              bValid  = Strbuild_Push_Utf8 (&Build, dwFull);
                              bPaired = true;
                           }
                           else
                           {
                              pCursor->nPos = nSave;
                           }
                        }

                        if (!bPaired)
                        {
                           bValid = Strbuild_Push_Utf8 (&Build, dwCode);
                        }
                     }
                     else
                     {
                        bValid = Strbuild_Push_Utf8 (&Build, dwCode);
                     }
                  }
                  else
                  {
                     bValid = false;
                  }
               }
               else
               {
                  bValid = false;
               }
            }
            else
            {
               bValid = false;
            }
         }
         else
         {
            bValid = Strbuild_Push (&Build, cByte);
         }
      }
   }
   else
   {
      bValid = false;
   }

   if (bValid  &&  bDone)
   {
      if (Strbuild_Push (&Build, '\0'))
      {
         sResult     = Build.aByte;                         // transfer ownership
         Build.aByte = NULL;
      }
   }

   Strbuild_Free (&Build);

   return sResult;
}

// ---------------------------------------------------------------------------
// Value parsers.
// ---------------------------------------------------------------------------

static SNEEZE_JSON* Parse_String (CURSOR* pCursor)
{
   SNEEZE_JSON* pResult = NULL;
   char*        sValue  = Parse_String_Raw (pCursor);

   if (sValue != NULL)
   {
      SNEEZE_JSON* pNode = Node_New (kSNEEZE_JSON_TYPE_STRING);

      if (pNode != NULL)
      {
         pNode->sValue = sValue;
         pResult       = pNode;
      }
      else
      {
         free (sValue);
      }
   }

   return pResult;
}

static SNEEZE_JSON* Parse_Number (CURSOR* pCursor)
{
   SNEEZE_JSON* pResult = NULL;
   const char*  pStart  = pCursor->s + pCursor->nPos;
   char*        pEnd    = NULL;
   double       dValue  = strtod (pStart, &pEnd);

   if (pEnd != pStart)
   {
      SNEEZE_JSON* pNode = Node_New (kSNEEZE_JSON_TYPE_NUMBER);

      if (pNode != NULL)
      {
         pNode->dValue  = dValue;
         pCursor->nPos += (size_t) (pEnd - pStart);
         pResult        = pNode;
      }
   }

   return pResult;
}

static SNEEZE_JSON* Parse_Keyword (CURSOR* pCursor)
{
   SNEEZE_JSON* pResult = NULL;
   const char*  pAt     = pCursor->s + pCursor->nPos;
   size_t       nLeft   = pCursor->nLen - pCursor->nPos;

   if ((nLeft >= 4)  &&  (memcmp (pAt, "true", 4) == 0))
   {
      SNEEZE_JSON* pNode = Node_New (kSNEEZE_JSON_TYPE_BOOL);

      if (pNode != NULL)
      {
         pNode->bValue  = true;
         pCursor->nPos += 4;
         pResult        = pNode;
      }
   }
   else if ((nLeft >= 5)  &&  (memcmp (pAt, "false", 5) == 0))
   {
      SNEEZE_JSON* pNode = Node_New (kSNEEZE_JSON_TYPE_BOOL);

      if (pNode != NULL)
      {
         pNode->bValue  = false;
         pCursor->nPos += 5;
         pResult        = pNode;
      }
   }
   else if ((nLeft >= 4)  &&  (memcmp (pAt, "null", 4) == 0))
   {
      SNEEZE_JSON* pNode = Node_New (kSNEEZE_JSON_TYPE_NULL);

      if (pNode != NULL)
      {
         pCursor->nPos += 4;
         pResult        = pNode;
      }
   }

   return pResult;
}

static SNEEZE_JSON* Parse_Array (CURSOR* pCursor)
{
   SNEEZE_JSON* pResult = NULL;
   SNEEZE_JSON* pArray  = Node_New (kSNEEZE_JSON_TYPE_ARRAY);
   bool         bValid  = (pArray != NULL);

   if (bValid)
   {
      SNEEZE_JSON* pTail = NULL;
      bool         bDone = false;

      pCursor->nPos++;                                      // '['
      Skip_Whitespace (pCursor);

      if ((pCursor->nPos < pCursor->nLen)  &&  (pCursor->s[pCursor->nPos] == ']'))
      {
         pCursor->nPos++;
         bDone = true;                                      // empty array
      }

      while (bValid  &&  (!bDone))
      {
         SNEEZE_JSON* pItem = Parse_Value (pCursor);

         if (pItem == NULL)
         {
            bValid = false;
         }
         else
         {
            if (pTail == NULL)
            {
               pArray->pChild = pItem;
            }
            else
            {
               pTail->pNext = pItem;
            }
            pTail = pItem;

            Skip_Whitespace (pCursor);

            if (pCursor->nPos < pCursor->nLen)
            {
               char cByte = pCursor->s[pCursor->nPos];

               pCursor->nPos++;

               if (cByte == ',')
               {
                  Skip_Whitespace (pCursor);
               }
               else if (cByte == ']')
               {
                  bDone = true;
               }
               else
               {
                  bValid = false;
               }
            }
            else
            {
               bValid = false;
            }
         }
      }
   }

   if (bValid)
   {
      pResult = pArray;
   }
   else
   {
      Json_Free (pArray);
   }

   return pResult;
}

static SNEEZE_JSON* Parse_Object (CURSOR* pCursor)
{
   SNEEZE_JSON* pResult = NULL;
   SNEEZE_JSON* pObject = Node_New (kSNEEZE_JSON_TYPE_OBJECT);
   bool         bValid  = (pObject != NULL);

   if (bValid)
   {
      SNEEZE_JSON* pTail = NULL;
      bool         bDone = false;

      pCursor->nPos++;                                      // '{'
      Skip_Whitespace (pCursor);

      if ((pCursor->nPos < pCursor->nLen)  &&  (pCursor->s[pCursor->nPos] == '}'))
      {
         pCursor->nPos++;
         bDone = true;                                      // empty object
      }

      while (bValid  &&  (!bDone))
      {
         char* sKey = NULL;

         Skip_Whitespace (pCursor);
         sKey = Parse_String_Raw (pCursor);

         if (sKey == NULL)
         {
            bValid = false;
         }
         else
         {
            Skip_Whitespace (pCursor);

            if ((pCursor->nPos < pCursor->nLen)  &&  (pCursor->s[pCursor->nPos] == ':'))
            {
               SNEEZE_JSON* pValue = NULL;

               pCursor->nPos++;
               pValue = Parse_Value (pCursor);

               if (pValue == NULL)
               {
                  free (sKey);
                  bValid = false;
               }
               else
               {
                  pValue->sKey = sKey;

                  if (pTail == NULL)
                  {
                     pObject->pChild = pValue;
                  }
                  else
                  {
                     pTail->pNext = pValue;
                  }
                  pTail = pValue;

                  Skip_Whitespace (pCursor);

                  if (pCursor->nPos < pCursor->nLen)
                  {
                     char cByte = pCursor->s[pCursor->nPos];

                     pCursor->nPos++;

                     if (cByte == ',')
                     {
                        // next member
                     }
                     else if (cByte == '}')
                     {
                        bDone = true;
                     }
                     else
                     {
                        bValid = false;
                     }
                  }
                  else
                  {
                     bValid = false;
                  }
               }
            }
            else
            {
               free (sKey);
               bValid = false;
            }
         }
      }
   }

   if (bValid)
   {
      pResult = pObject;
   }
   else
   {
      Json_Free (pObject);
   }

   return pResult;
}

static SNEEZE_JSON* Parse_Value (CURSOR* pCursor)
{
   SNEEZE_JSON* pResult = NULL;

   Skip_Whitespace (pCursor);

   if (pCursor->nPos < pCursor->nLen)
   {
      char cByte = pCursor->s[pCursor->nPos];

      if (cByte == '{')
      {
         pResult = Parse_Object (pCursor);
      }
      else if (cByte == '[')
      {
         pResult = Parse_Array (pCursor);
      }
      else if (cByte == '"')
      {
         pResult = Parse_String (pCursor);
      }
      else if ((cByte == '-')  ||  ((cByte >= '0')  &&  (cByte <= '9')))
      {
         pResult = Parse_Number (pCursor);
      }
      else
      {
         pResult = Parse_Keyword (pCursor);
      }
   }

   return pResult;
}

// ---------------------------------------------------------------------------
// Public surface.
// ---------------------------------------------------------------------------

SNEEZE_JSON* Json_Parse (const char* sText)
{
   SNEEZE_JSON* pResult = NULL;

   if (sText != NULL)
   {
      CURSOR Cursor;

      Cursor.s    = sText;
      Cursor.nPos = 0;
      Cursor.nLen = strlen (sText);

      pResult = Parse_Value (&Cursor);
   }

   return pResult;
}

void Json_Free (SNEEZE_JSON* pJson)
{
   if (pJson != NULL)
   {
      SNEEZE_JSON* pChild = pJson->pChild;

      while (pChild != NULL)
      {
         SNEEZE_JSON* pNext = pChild->pNext;

         Json_Free (pChild);
         pChild = pNext;
      }

      free (pJson->sValue);
      free (pJson->sKey);
      free (pJson);
   }
}

const SNEEZE_JSON* Json_Member (const SNEEZE_JSON* pJson, const char* sKey)
{
   const SNEEZE_JSON* pResult = NULL;

   if ((pJson != NULL)  &&  (pJson->eType == kSNEEZE_JSON_TYPE_OBJECT)  &&  (sKey != NULL))
   {
      const SNEEZE_JSON* pChild = pJson->pChild;

      while ((pChild != NULL)  &&  (pResult == NULL))
      {
         if ((pChild->sKey != NULL)  &&  (strcmp (pChild->sKey, sKey) == 0))
         {
            pResult = pChild;
         }

         pChild = pChild->pNext;
      }
   }

   return pResult;
}

const SNEEZE_JSON* Json_Index (const SNEEZE_JSON* pJson, int32_t nIz)
{
   const SNEEZE_JSON* pResult = NULL;

   if ((pJson != NULL)  &&  (pJson->eType == kSNEEZE_JSON_TYPE_ARRAY)  &&  (nIz >= 0))
   {
      const SNEEZE_JSON* pChild = pJson->pChild;
      int32_t            nAt    = 0;

      while ((pChild != NULL)  &&  (pResult == NULL))
      {
         if (nAt == nIz)
         {
            pResult = pChild;
         }

         nAt++;
         pChild = pChild->pNext;
      }
   }

   return pResult;
}

int32_t Json_Length (const SNEEZE_JSON* pJson)
{
   int32_t nResult = 0;

   if ((pJson != NULL)  &&  ((pJson->eType == kSNEEZE_JSON_TYPE_ARRAY)  ||  (pJson->eType == kSNEEZE_JSON_TYPE_OBJECT)))
   {
      const SNEEZE_JSON* pChild = pJson->pChild;

      while (pChild != NULL)
      {
         nResult++;
         pChild = pChild->pNext;
      }
   }

   return nResult;
}

const char* Json_As_String (const SNEEZE_JSON* pJson)
{
   const char* sResult = "";

   if ((pJson != NULL)  &&  (pJson->eType == kSNEEZE_JSON_TYPE_STRING)  &&  (pJson->sValue != NULL))
   {
      sResult = pJson->sValue;
   }

   return sResult;
}

bool Json_As_Bool (const SNEEZE_JSON* pJson)
{
   bool bResult = false;

   if ((pJson != NULL)  &&  (pJson->eType == kSNEEZE_JSON_TYPE_BOOL))
   {
      bResult = pJson->bValue;
   }

   return bResult;
}

double Json_As_Number (const SNEEZE_JSON* pJson)
{
   double dResult = 0.0;

   if ((pJson != NULL)  &&  (pJson->eType == kSNEEZE_JSON_TYPE_NUMBER))
   {
      dResult = pJson->dValue;
   }

   return dResult;
}
