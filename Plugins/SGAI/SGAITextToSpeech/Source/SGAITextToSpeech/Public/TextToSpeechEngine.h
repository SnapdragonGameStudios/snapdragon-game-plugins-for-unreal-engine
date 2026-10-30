// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "Components/AudioComponent.h"
#include "CoreMinimal.h"
#include "HAL/ThreadSafeBool.h"
#include "ISGAITextToSpeech.h"
#include "Sound/SoundWaveProcedural.h"
#include "TextToSpeechTypes.h"

#include "TextToSpeechEngine.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogSGAITextToSpeech, Warning, All);

/**
 * @brief Delegate called when the tts engine initialization completes.
 * @param IsInitialized True if initialization was successful, false otherwise.
 */
DECLARE_DYNAMIC_DELEGATE_OneParam(FOnTTSInitialized, bool, IsInitialized);
DECLARE_DELEGATE_OneParam(FOnTTSInitializedNative, bool);
DECLARE_DYNAMIC_DELEGATE_OneParam(FOnTTSError, int, ErrorCode);

UCLASS(Blueprintable, ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class SGAITEXTTOSPEECH_API UTextToSpeechEngine : public UObject
{
    GENERATED_BODY()

  public:
    UTextToSpeechEngine();
    /**
     * @brief Constructor for VTable helper (used by Unreal's reflection system).
     * @param Helper VTable helper reference.
     */
    UTextToSpeechEngine(FVTableHelper &Helper);

    virtual ~UTextToSpeechEngine();

    /**
     * Initialize the TTS engine with the given configuration (Blueprint-friendly).
     * @param Config Configuration parameters for the TTS engine
     * @param OnInitialized Dynamic delegate invoked on the game thread when initialization completes.
     */
    UFUNCTION(BlueprintCallable, Category = "Text To Speech")
    virtual void Initialize(const FTTSConfigurationSettings &Config, const FOnTTSInitialized &OnInitialized);

    /**
     * Initialize the TTS engine with the given configuration (C++ overload).
     * Bind with FOnTTSInitializedNative::CreateLambda / CreateWeakLambda / CreateUObject etc.
     * @param Config Configuration parameters for the TTS engine
     * @param OnInitialized Delegate invoked on the game thread with the initialization result.
     */
    virtual void Initialize(const FTTSConfigurationSettings &Config, const FOnTTSInitializedNative &OnInitialized);

    /**
     * Deinitialize the TTS engine and release resources
     */
    UFUNCTION(BlueprintCallable, Category = "Text To Speech")
    virtual void Uninitialize();

    /**
     * @brief Called when the object begins the destruction process.
     *
     * Overrides UObject::BeginDestroy to ensure proper cleanup of speech recognizer resources.
     */
    virtual void BeginDestroy() override;

    /**
     * Start speech synthesis for the given text
     * @param Text The text to convert to speech
     * @return Error code indicating success or failure
     */
    UFUNCTION(BlueprintCallable, Category = "Text To Speech")
    virtual ETTSErrorCode Speak(const FString &Text, UAudioComponent *audioComponent, const FOnTTSError &OnError);

    /**
     * Stop the current speech synthesis
     */
    UFUNCTION(BlueprintCallable, Category = "Text To Speech")
    virtual void Stop();

    /**
     * Get the current configuration
     */
    UFUNCTION(BlueprintPure, Category = "Text To Speech")
    const FTTSConfigurationSettings &GetConfig() const
    {
        return ConfigurationSettings;
    }

  private:
    TUniquePtr<ISGAITextToSpeech> GetTextToSpeechInstance();
    void OnSoundWaveDataUnderflow(USoundWaveProcedural *InSoundWave, int32 BytesNeeded);
    void StopAudioIfDrained(USoundWaveProcedural *InSoundWave);

  private:
    TUniquePtr<ISGAITextToSpeech> TextToSpeechImpl;
    TFuture<bool> IsInitialized;
    FTTSConfigurationSettings ConfigurationSettings;
    USoundWaveProcedural *SoundWave = nullptr;
    TWeakObjectPtr<UAudioComponent> ActiveAudioComponent;
    FThreadSafeBool bSynthesisComplete = false;
};
