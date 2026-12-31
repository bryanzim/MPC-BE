/*
 * (C) 2018-2024 see Authors.txt
 *
 * This file is part of MPC-BE.
 *
 * MPC-BE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-BE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

class CGolombBuffer;

const BYTE AOT_AAC_MAIN{ 1U };  /**< AAC Main Profile                             */
const BYTE AOT_AAC_LC{ 2U };  /**< AAC Low Complexity                           */
const BYTE AOT_AAC_SSR{ 3U };  /**< AAC Scalable Sample Rate                     */
const BYTE AOT_AAC_LTP{ 4U };  /**< AAC Long Term Predictor                      */
const BYTE AOT_SBR{ 5U };  /**< Spectral Band Replication                    */
const BYTE AOT_AAC_SCALABLE{ 6U };  /**< AAC Scalable                                 */
const BYTE AOT_TWINVQ{ 7U };  /**< Twin VQ                                      */
const BYTE AOT_CELP{ 8U };  /**< CELP                                         */
const BYTE AOT_HVXC{ 9U };  /**< HVXC                                         */
const BYTE AOT_TTSI{ 12U }; /**< TTSI                                         */
const BYTE AOT_MAIN_SYNTHETIC{ 13U }; /**< Main Synthetic                               */
const BYTE AOT_WAVETABLE_SYNTHESIS{ 14U }; /**< WavetableSynthesis                           */
const BYTE AOT_GENERAL_MIDI{ 15U }; /**< General MIDI                                 */
const BYTE AOT_ALGORITHMIC_SYNTHESIS{ 16U }; /**< Algorithmic Synthesis                        */
const BYTE AOT_ER_AAC_LC{ 17U }; /**< Error Resilient AAC Low Complexity           */
const BYTE AOT_ER_AAC_LTP{ 19U }; /**< Error Resilient AAC Long Term Prediction     */
const BYTE AOT_ER_AAC_SCALABLE{ 20U }; /**< Error Resilient AAC Scalable                 */
const BYTE AOT_ER_TWINVQ{ 21U }; /**< Error Resilient Twin VQ                      */
const BYTE AOT_ER_BSAC{ 22U }; /**< Error Resilient Bit Sliced Arithmetic Coding */
const BYTE AOT_ER_AAC_LD{ 23U }; /**< Error Resilient AAC Low Delay                */
const BYTE AOT_ER_CELP{ 24U }; /**< Error Resilient CELP                         */
const BYTE AOT_ER_HVXC{ 25U }; /**< Error Resilient HVXC                         */
const BYTE AOT_ER_HILN{ 26U }; /**< Error Resilient HILN                         */
const BYTE AOT_ER_PARAMETRIC{ 27U }; /**< Error Resilient Parametric                   */
const BYTE AOT_SSC{ 28U }; /**< SSC                                          */
const BYTE AOT_PS{ 29U }; /**< Parametric Stereo                            */
const BYTE AOT_MPEG_SURROUND{ 30U }; /**< MPEG Surround                                */
const BYTE AOT_LAYER_1{ 32U }; /**< MPEG Layer 1                                 */
const BYTE AOT_LAYER_2{ 33U }; /**< MPEG Layer 2                                 */
const BYTE AOT_LAYER_3{ 34U }; /**< MPEG Layer 3                                 */
const BYTE AOT_DST{ 35U }; /**< DST Direct Stream Transfer                   */
const BYTE AOT_ALS{ 36U }; /**< ALS Lossless Coding                          */
const BYTE AOT_SLS{ 37U }; /**< SLS Scalable Lossless Coding                 */
const BYTE AOT_SLS_NON_CORE{ 38U }; /**< SLS Sclable Lossless Coding Non-Core         */
const BYTE AOT_ER_AAC_ELD{ 39U }; /**< Error Resilient AAC ELD                      */
const BYTE AOT_SMR_SIMPLE{ 40U }; /**< SMR Simple                                   */
const BYTE AOT_SMR_MAIN{ 41U }; /**< SMR Main                                     */
const BYTE AOT_USAC{ 42U }; /**< Unified Speech and Audio Coding / xHE-AAC    */

class CMP4AudioDecoderConfig {
public:
    explicit CMP4AudioDecoderConfig() = default;
    ~CMP4AudioDecoderConfig() = default;

    [[nodiscard]] bool ParseProgramConfigElement(CGolombBuffer& parser);

    [[nodiscard]] bool Parse(const BYTE* const data, const int data_size);
    [[nodiscard]] bool Parse(CGolombBuffer& parser);

    BYTE         m_ObjectType{ 0U };     /**< Type identifier for the audio data */
    BYTE         m_SamplingFrequencyIndex{ 0U };     /**< Index of the sampling frequency in the sampling frequency table */
    unsigned int m_SamplingFrequency{ 0U };     /**< Sampling frequency */
    BYTE         m_ChannelCount{ 0U };     /**< Number of audio channels */
    BYTE         m_ChannelConfiguration{ 0U };     /**< Channel configuration */
    bool         m_FrameLengthFlag{ false }; /**< Frame Length Flag     */
    bool         m_DependsOnCoreCoder{ false }; /**< Depends on Core Coder */
    unsigned int m_CoreCoderDelay{ 0U };     /**< Core Code delay       */

    struct {
        bool     m_SbrPresent{ false }; /**< SBR is present        */
        bool     m_PsPresent{ false }; /**< PS is present         */
        BYTE     m_ObjectType{ 0U };     /**< Extension object type */
    } m_Extension;

private:
    [[nodiscard]] bool ParseAudioObjectType(CGolombBuffer& parser, BYTE& object_type);
    [[nodiscard]] bool ParseGASpecificInfo(CGolombBuffer& parser);
    [[nodiscard]] bool ParseSamplingFrequency(CGolombBuffer& parser,
                                BYTE&          sampling_frequency_index,
                                unsigned int&  sampling_frequency);
    [[nodiscard]] bool ParseExtension(CGolombBuffer& parser);
};
