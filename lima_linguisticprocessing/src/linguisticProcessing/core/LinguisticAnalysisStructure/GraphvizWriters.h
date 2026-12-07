// Copyright 2002-2022 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/**
 * Header-only helpers writing analysis graphs in the GraphViz dot format,
 * shared by the dot graph writers (formerly in PosTagger).
 */

#ifndef LIMA_LINGUISTICANALYSISSTRUCTURE_GRAPHVIZWRITERS_H
#define LIMA_LINGUISTICANALYSISSTRUCTURE_GRAPHVIZWRITERS_H

#include "linguisticProcessing/core/LinguisticAnalysisStructure/LinguisticGraph.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/MorphoSyntacticData.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/Token.h"
#include "linguisticProcessing/common/linguisticData/languageData.h"
#include "linguisticProcessing/common/PropertyCode/PropertyCodeManager.h"
#include "common/MediaticData/mediaticData.h"
#include "common/Data/strwstrtools.h"

#include <deque>
#include <map>
#include <ostream>
#include <string>

namespace Lima
{
namespace LinguisticProcessing
{

/** Writes the graph, node and edge options of a GraphViz graph */
struct LimaGraphGraphvizGraphWriter 
{
  LimaGraphGraphvizGraphWriter(
                               const std::map<std::string,std::string>& graphDotOptions,
                               const std::map<std::string,std::string>& nodeDotOptions,
      const std::map<std::string,std::string>& edgeDotOptions):
      m_graphDotOptions(graphDotOptions),
                        m_nodeDotOptions(nodeDotOptions),
                                         m_edgeDotOptions(edgeDotOptions)
                                         {
                                         }

                                         void operator()(std::ostream& out) const 
                                         {
                                           out << "graph [";
                                           std::map<std::string,std::string>::const_iterator git, git_end;
                                           git = m_graphDotOptions.begin(); git_end = m_graphDotOptions.end();
                                           if (git != git_end)
                                           {
                                             out << (*git).first << "=" << (*git).second;
                                             git++;
                                           }
                                           for (; git != git_end; git++)
                                           {
                                             out << "," << (*git).first << "=" << (*git).second;
                                           }
                                           out << "]" << std::endl;

                                           out << "node [";
                                           std::map<std::string,std::string>::const_iterator nit, nit_end;
                                           nit = m_nodeDotOptions.begin(); nit_end = m_nodeDotOptions.end();
                                           if (nit != nit_end)
                                           {
                                             out << (*nit).first << "=" << (*nit).second;
                                             nit++;
                                           }
                                           for (; nit != nit_end; nit++)
                                           {
                                             out << "," << (*nit).first << "=" << (*nit).second;
                                           }
                                           out << "]" << std::endl;

                                           out << "edge [";
                                           std::map<std::string,std::string>::const_iterator eit, eit_end;
                                           eit = m_edgeDotOptions.begin(); eit_end = m_edgeDotOptions.end();
                                           if (eit != eit_end)
                                           {
                                             out << (*eit).first << "=" << (*eit).second;
                                             eit++;
                                           }
                                           for (; eit != eit_end; eit++)
                                           {
                                             out << "," << (*eit).first << "=" << (*eit).second;
                                           }
                                           out << "]" << std::endl;
                                         }
  
  private:
    const std::map<std::string,std::string>& m_graphDotOptions;
    const std::map<std::string,std::string>& m_nodeDotOptions;
    const std::map<std::string,std::string>& m_edgeDotOptions;

};

namespace LinguisticAnalysisStructure
{

/** Writes a vertex of a linguistic graph (form, status, categories...) */
template <typename Graph, typename Vertex> class PosTaggingVertexWriter
{
public:
  PosTaggingVertexWriter(const Graph* graph,
                          MediaId language,
                          const std::deque<std::string>& display):
    m_graph(graph),
    m_language(language),
    m_display(display)
  {
    m_propertyCodeManager=&(static_cast<const Common::MediaticData::LanguageData&>(Common::MediaticData::MediaticData::single().mediaData(language)).getPropertyCodeManager());
  }

  void operator()(std::ostream& out, const Vertex& v) const
  {

    const Common::PropertyCode::PropertyManager& macroManager = m_propertyCodeManager->getPropertyManager("MACRO");
    const Common::PropertyCode::PropertyManager& microManager = m_propertyCodeManager->getPropertyManager("MICRO");
    const FsaStringsPool& stringspool= Common::MediaticData::MediaticData::single().stringsPool(m_language);
/*    if ( (in_degree(v, *m_graph) == 0) && (out_degree(v, *m_graph) == 0) )
    {
        return;
    }*/
    LinguisticAnalysisStructure::MorphoSyntacticData* data=get(vertex_data,*m_graph,v);

     out << "[label=\"" << v << "\\l";
     if (data == 0)
     {
      out << "no FullToken";
     }
     else
     {
       auto token = get(vertex_token,*m_graph, v);
       if (m_display.size()==0)
       {
         out << token->stringForm().toStdString()
              << " ["
              << microManager.getPropertyAccessor().readValue(data->begin()->properties)
              << "] ";
       }
       else
       {
          for (auto it = m_display.cbegin(); it != m_display.cend(); it++)
          {
            if (it!=m_display.begin())
            {
              out << "\\l";
            }
            if ( *it == "position" )
            {
              out << token->position();
            }
            else if (*it == "length" )
            {
              out << token->length();
            }
            else if (*it == "tstatus")
            {
              out << Common::Misc::limastring2utf8stdstring(token->status().defaultKey());
            }
            else if (*it == "text")
            {
              auto ls = token->stringForm();
              int index=ls.indexOf('"');
              if (index!=-1)
              {
                ls[index] = QChar('\'');
              }
              out << ls.toStdString();
            }
            else if (*it == "inflectedform" )
            {
              const auto& forms = data->allInflectedForms();
              for (auto formItr = forms.cbegin(); formItr != forms.cend();
                   formItr++)
              {
                if (formItr != forms.begin())
                {
                  out << "#";
                }
                auto ls = stringspool[*formItr];
                int index = ls.indexOf('"');
                if (index!=-1)
                {
                  ls[index] = QChar('\'');
                }
                out << ls.toStdString();
              }
            }
            else if (*it == "lemme" )
            {
              const auto& forms = data->allLemma();
              for (auto formItr = forms.cbegin(); formItr != forms.cend();
                   formItr++)
              {
                if (formItr!=forms.begin())
                {
                  out << "#";
                }
                auto ls = stringspool[*formItr];
                auto index = ls.indexOf('"');
                if (index!=-1)
                {
                  ls[index] = QChar('\'');
                }
                out << ls.toStdString();
              }
            }
            else if (*it == "symbolicmicrocategory" )
            {
              std::set<LinguisticCode> micros;
              data->allValues(microManager.getPropertyAccessor(), micros);
              for (auto it = micros.cbegin(); it != micros.cend(); it++)
              {
                if (it != micros.begin())
                {
                  out << "#";
                }
                out << microManager.getPropertySymbolicValue(*it);
             }
            }
            else if (*it == "numericmicrocategory" )
            {
              std::set<LinguisticCode> micros;
              data->allValues(microManager.getPropertyAccessor(), micros);
              for (auto it = micros.cbegin(); it != micros.cend(); it++)
              {
                if (it!=micros.begin())
                {
                  out << "#";
                }
                out << it->toString();
              }
            }
            else if (*it == "symbolicmacrocategory" )
            {
              std::set<LinguisticCode> macros;
              data->allValues(macroManager.getPropertyAccessor(), macros);
              for (auto it = macros.cbegin(); it != macros.cend(); it++)
              {
                if (it!=macros.begin()) out << "#";
                out << macroManager.getPropertySymbolicValue(*it);
              }
            }
            else if (*it == "numericmacrocategory" )
            {
              std::set<LinguisticCode> macros;
              data->allValues(macroManager.getPropertyAccessor(), macros);
              for (auto it = macros.cbegin(); it != macros.cend(); it++)
              {
                if (it!=macros.begin()) out << "#";
                out << it->toString();
              }
            }
            else if (*it == "genders" )
            {
              const auto& genderManager = m_propertyCodeManager->getPropertyManager("GENDER");
              std::set< LinguisticCode > genders;
              data->allValues(genderManager.getPropertyAccessor(), genders);
              auto itgenders = genders.cbegin();
              auto itgenders_end = genders.cend();
              if ( (itgenders != itgenders_end) && (*itgenders != NONE_1) )
              {
                out << genderManager.getPropertySymbolicValue(*itgenders);
                itgenders++;
              }
              for (; itgenders != itgenders_end; itgenders++)
              {
                if (*itgenders != NONE_1)
                {
                  out << "," << genderManager.getPropertySymbolicValue(*itgenders);
                }
              }
            }
            else if (*it == "numbers" )
            {
              const auto& numberManager = m_propertyCodeManager->getPropertyManager("NUMBER");
              std::set< LinguisticCode > numbers;
              data->allValues(numberManager.getPropertyAccessor(), numbers);
              auto itnumbers = numbers.cbegin();
              auto itnumbers_end = numbers.cend();
              if ( (itnumbers != itnumbers_end) && (*itnumbers != NONE_1) )
              {
                out << numberManager.getPropertySymbolicValue(*itnumbers);
                itnumbers++;
              }
              for (; itnumbers != itnumbers_end; itnumbers++)
                if (*itnumbers != NONE_1)
                  out << "," << numberManager.getPropertySymbolicValue(*itnumbers);
            }
            else if (*it == "syntax" )
            {
              const auto& syntaxManager = m_propertyCodeManager->getPropertyManager("SYNTAX");
              std::set< LinguisticCode > syntax;
              data->allValues(syntaxManager.getPropertyAccessor(), syntax);
              auto itn = syntax.cbegin();
              auto itn_end = syntax.cend();
              if ( (itn!= itn_end) && (*itn != NONE_1) )
              {
                out << syntaxManager.getPropertySymbolicValue(*itn);
                itn++;
              }
              for (; itn != itn_end; itn++)
              {
                if (*itn != NONE_1)
                {
                  out << ",L_NONE";
                }
              }
            }
          }
          out << "\\l";
       }
     }
     out << "\",fontname=\"Monospace\",fontsize=\"9\"]";
  }
  private:
  const Graph* m_graph;
  const MediaId m_language;
  const Common::PropertyCode::PropertyCodeManager* m_propertyCodeManager;
  std::deque<std::string> m_display;
};

} // LinguisticAnalysisStructure
} // LinguisticProcessing
} // Lima

#endif
