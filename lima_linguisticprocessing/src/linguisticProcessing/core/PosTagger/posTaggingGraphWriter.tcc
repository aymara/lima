// Copyright 2002-2020 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

template <typename Graph, typename Edge> class PosTaggingEdgeWriter
{
public:
  PosTaggingEdgeWriter(
    MediaId language,
    const Graph* graph,
    const Lima::LinguisticProcessing::PosTagger::TrigramMatrix* trigramMatrix,
    const Lima::LinguisticProcessing::PosTagger::BigramMatrix* bigramMatrix) :
    m_graph(graph),
    m_trigramMatrix(trigramMatrix),
    m_bigramMatrix(bigramMatrix)
  {
    m_propertyCodeManager=&(static_cast<const Common::MediaticData::LanguageData&>(Common::MediaticData::MediaticData::single().mediaData(language)).getPropertyCodeManager());
  }

  void operator()(std::ostream& out, const Edge& e) const
  {
    const auto& microManager = m_propertyCodeManager->getPropertyManager("MICRO");

    bool hasNonValidTrigram = false;
    bool hasNonValidBigram = false;

    std::vector<std::vector<LinguisticCode> > gramNotFound;
    std::vector<LinguisticCode> gram;

    LinguisticCode cat1, cat2, cat3;
    auto d3 = get(vertex_data,*m_graph,target(e,*m_graph));
    if (d3 != nullptr && !d3->empty())
    {
      cat3 = microManager.getPropertyAccessor().readValue(d3->begin()->properties);
    }
    auto d2 = get(vertex_data,*m_graph,source(e,*m_graph));
    if (d2 !=0 && !d2->empty())
    {
      cat2 = microManager.getPropertyAccessor().readValue(d2->begin()->properties);
    }
    gram.push_back(cat2);
    gram.push_back(cat3);

    LinguisticGraphInEdgeIt inItr, inItrEnd;
    for(boost::tie(inItr,inItrEnd) = in_edges(source(e,*m_graph),*m_graph);
        inItr!=inItrEnd;
        inItr++)
    {
      auto d1 = get(vertex_data,*m_graph,source(*inItr,*m_graph));
      if (d1 != 0 && !d1->empty())
      {
        cat1 = microManager.getPropertyAccessor().readValue(d1->begin()->properties);
      }
      if (m_trigramMatrix != nullptr && !m_trigramMatrix->exists(cat1, cat2, cat3))
      {
        hasNonValidTrigram = true;
        gramNotFound.push_back(gram);
        gramNotFound.back().insert(gramNotFound.back().begin(), cat1);
      }

    }
    if (hasNonValidTrigram)
    {
      // check if bigram is valid
      if (m_bigramMatrix != nullptr && !m_bigramMatrix->exists(cat2, cat3))
      {
        gramNotFound.push_back(gram);
        hasNonValidBigram = true;
      }
    }

    out << "[label=\"";
    for (auto it = gramNotFound.begin(); it != gramNotFound.end(); it++)
    {
      copy(it->begin(), it->end(),
           std::ostream_iterator<LinguisticCode>(out,","));
      out << "\\l";
    }
    out << "\",style=";
    if (hasNonValidBigram)
    {
      out << "dotted";
    }
    else if (hasNonValidTrigram)
    {
      out << "dashed";
    }
    else
    {
      out << "solid";
    }
    out << ",fontname=\"Monospace\",fontsize=\"9\"]";
  }


  private:
    const Graph* m_graph;
    const Lima::LinguisticProcessing::PosTagger::TrigramMatrix* m_trigramMatrix;
    const Lima::LinguisticProcessing::PosTagger::BigramMatrix* m_bigramMatrix;
    const Common::PropertyCode::PropertyCodeManager* m_propertyCodeManager;
 };
