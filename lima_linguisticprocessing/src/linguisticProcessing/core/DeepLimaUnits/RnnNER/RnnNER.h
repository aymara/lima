// Copyright 2002-2022 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef LIMA_LINGUISTICPROCESSING_Tagger_RnnNER_H
#define LIMA_LINGUISTICPROCESSING_Tagger_RnnNER_H

#include "RnnNERExport.h"
#include "common/MediaProcessors/MediaProcessUnit.h"

namespace Lima::LinguisticProcessing::DeepLimaUnits::RnnNER
{

#define RNNNER_CLASSID "RnnNER"

class RnnNERPrivate;


/** @brief Neural named entity recognizer (deeplima entity tagger)
*
* Tags the tokens of a graph with IOB2 entity tags (B-PER, I-PER, O...) using a
* deeplima tagging model, then creates a specific entity for each tagged span,
* with the same action (CreateSpecificEntity) as the ModEx rules. The entity
* vertices therefore look the same as the rule-based ones to the following
* units and dumpers.
*
* Parameters:
* - model_prefix (required): model file name, without extension, in
*   RnnNER/<media>/. "$udlang" is replaced by the udlang treebank name (e.g.
*   eng-UD_English-EWT) and "$lang" by its language code (e.g. eng).
* - graph: the graph to work on (default: PosGraph).
* - data: the sentence boundaries data (default: SentenceBoundaries).
*
* An optional <model>.cfg file next to the model maps the model entity types
* to LIMA entity types, one "TYPE:Group.TYPE" per line. Without it, PER, LOC,
* ORG and MISC are mapped to the Person, Location, Organization and
* Miscellaneous types.
*
* Tokens that already are specific entities (e.g. found by ModEx rules run
* before this unit) are kept: no neural entity is created over them.
*
* IOPES:
* - Input: the graph (PosGraph by default), AnnotationData, SentenceBoundaries
* - Output: specific entity vertices in the graph, SpecificEntity annotations
*/
class LIMA_RNNNER_EXPORT RnnNER : public MediaProcessUnit
{
public:
    RnnNER();
    virtual ~RnnNER() override;

    void init(Lima::Common::XMLConfigurationFiles::GroupConfigurationStructure& unitConfiguration,
              Manager* manager) override;

    LimaStatusCode process(AnalysisContent& analysis) const override;

private:
    RnnNERPrivate* m_d;
};

} // namespace Lima

#endif
