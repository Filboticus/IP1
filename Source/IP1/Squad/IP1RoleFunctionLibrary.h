// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "IP1Role.h"
#include "IP1RoleFunctionLibrary.generated.h"

/**
 * 
 */
UCLASS()
class IP1_API UIP1RoleFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public: 
	
	UFUNCTION(BlueprintPure, Category = "Roles")
	static TArray<EIP1Role> GetAllRoleTypes();
	
	UFUNCTION(BlueprintPure, Category = "Roles")
	static TArray<EIP1Role> GetInventoryRoleTypes();
};
