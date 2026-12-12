#include "inc/CJT.h"
#include <atomic>
#include <list>
#include <thread>
#include <vector>
#include <mutex>

namespace CJT
{
	using json = nlohmann::json;

	json CityCollection::updateVerts(json* boundaries) {

		if (boundaries->is_array())
		{
			if (boundaries->size() < 1)
			{
				return *boundaries;
			}

			for (json::iterator obb = boundaries->begin(); obb != boundaries->end(); ++obb)
			{
				json* subvalue = &obb.value();
				*subvalue = updateVerts(subvalue);
			}
			return *boundaries;
		}
		if (!boundaries->is_number_integer()) { return {}; }

		CJTPoint currentCoord = indx2VerticesMap_.at((int)*boundaries);
		int currentCorrectIdx = vertices2IndxMap_.at(currentCoord);
		return json(currentCorrectIdx);
	}

	void CityCollection::cullRepeatingVerts(json* boundaries, std::vector<int>& eliminatedFaces)
	{
		// check if face list
		if (!boundaries->is_array()) { return; }
		if (boundaries->empty()) { return; }

		if (!boundaries->at(0).is_array()) { return; }
		if (boundaries->at(0).empty()) { return; }

		if (!boundaries->at(0).at(0).is_array()) { return; }
		if (boundaries->at(0).at(0).empty()) { return; }

		if (!boundaries->at(0).at(0).at(0).is_number())
		{
			for (json::iterator obb = boundaries->begin(); obb != boundaries->end(); ++obb)
			{
				json* subvalue = &obb.value();
				cullRepeatingVerts(subvalue, eliminatedFaces);
			}
			return;
		}

		//is face list
		int num = 0;
		for (json::iterator obb = boundaries->begin(); obb != boundaries->end(); ++obb)
		{
			json* faceObject = &obb.value();
			json correctedFace;

			bool isOuter = true;
			for (json::iterator ringObb = faceObject->begin(); ringObb != faceObject->end(); ++ringObb)
			{
				json* ringObject = &ringObb.value();

				std::vector<int> correctedVertList;
				for (size_t i = 0; i < ringObject->size(); i++)
				{
					int currentVertIdx = ringObject->at(i);
					int nextVertIdx = ringObject->at(0);

					if (i + 1 != ringObject->size())
					{
						nextVertIdx = ringObject->at(i + 1);
					}

					if (currentVertIdx != nextVertIdx)
					{
						correctedVertList.emplace_back(currentVertIdx);
					}
				}

				if (correctedVertList.size() < 3)
				{
					if (isOuter == true)
					{
						eliminatedFaces.emplace_back(num);
					}
					break;
				}
				else
				{
					correctedFace.emplace_back(correctedVertList);
				}
				isOuter = false;
			}
			num++;
			*faceObject = correctedFace;
		}

		std::reverse(eliminatedFaces.begin(), eliminatedFaces.end());
		for (int delInd : eliminatedFaces)
		{
			boundaries->erase(delInd);
		}
		return;
	}

	void CityCollection::eliminateZeroAreaVerts(json* boundaries, std::vector<int>& eliminatedFaces)
	{
		// check if face list
		if (!boundaries->at(0).is_array()) { return; }
		if (boundaries->at(0).empty()) { return; }

		if (!boundaries->at(0).at(0).is_array()) { return; }
		if (boundaries->at(0).at(0).empty()) { return; }

		if (!boundaries->at(0).at(0).at(0).is_number())
		{
			for (json::iterator obb = boundaries->begin(); obb != boundaries->end(); ++obb)
			{
				json* subvalue = &obb.value();
				cullRepeatingVerts(subvalue, eliminatedFaces);
			}
			return;
		}
		//is face list
		int num = 0;
		for (json::iterator obb = boundaries->begin(); obb != boundaries->end(); ++obb)
		{
			json* faceObject = &obb.value();
			json correctedFace;

			for (json::iterator ringObb = faceObject->begin(); ringObb != faceObject->end(); ++ringObb)
			{
				json* ringObject = &ringObb.value();

				std::vector<int> correctedVertList;
				for (size_t i = 0; i < ringObject->size(); i++)
				{
					int currentVertIdx = ringObject->at(i);
					CJTPoint currentPoint = indx2VerticesMap_.at(currentVertIdx);
					// get neighbours
					int nextVertIdx = ringObject->at(0);
					if (i + 1 < ringObject->size()) { nextVertIdx = ringObject->at(i + 1); }
					CJTPoint nextPoint = indx2VerticesMap_.at(nextVertIdx);
					int prevVertIdx = ringObject->at(ringObject->size() - 1);
					if (i > 0)  { prevVertIdx = ringObject->at(i - 1);  }
					CJTPoint prevPoint = indx2VerticesMap_.at(prevVertIdx);
					// construct vector
					CJTVector nextVec(currentPoint - nextPoint);
					CJTVector prevVec(prevPoint - currentPoint);

					if (!nextVec.isParallel(prevVec))
					{

					}
				}

			}
		}

	}

	void CityCollection::updateIdx2VertMap()
	{
		// using the indx2vert and vert2indx map translate the indx to the compressed one
		for (auto obb = cityObjects_.begin(); obb != cityObjects_.end(); ++obb)
		{
			CityObject currentCityObject = obb->second;

			if (!currentCityObject.hasGeo()) { continue; }

			std::vector<GeoObject*> curentGeoObjects = currentCityObject.getGeoObjectsPtr();

			for (size_t i = 0; i < curentGeoObjects.size(); i++)
			{
				GeoObject* currentGeoObject = curentGeoObjects[i];
				json boundaries = currentGeoObject->getBoundaries();

				std::string geoType = currentGeoObject->getType();
				currentGeoObject->setBoundaries(updateVerts(&boundaries));
			}
			cityObjects_[obb->first] = currentCityObject;
		}

		indx2VerticesMap_.clear();
		indx2VerticesMap_.reserve(vertices2IndxMap_.size());
		for (const auto& [vert, indx] : vertices2IndxMap_)
		{
			indx2VerticesMap_.emplace(indx, vert);
		}
		return;
	}

	std::vector<int> getFlatVerts(const json& boundaries) {
		std::vector<int> collection;

		if (boundaries.empty()) { return collection; }

		if (boundaries[0].type() == json::value_t::number_unsigned || boundaries[0].type() == json::value_t::number_integer)
		{
			for (json boundary : boundaries)
			{
				collection.emplace_back(boundary);
			}
		}
		else
		{
			for (json subvalue : boundaries)
			{
				std::vector<int> outputboundaries = getFlatVerts(subvalue);

				for (json boundary : outputboundaries)
				{
					collection.emplace_back(boundary);
				}
			}
		}
		return collection;
	}

	int findIdxVector(const std::vector<std::string>& searchVector, const std::string& name) 
	{
		for (int i = 0; i < searchVector.size(); i++)
		{
			if (searchVector[i] == name)
			{
				return i;
			}
		}
		return -1;
	}


	CJTVector::CJTVector(const CJTPoint& other)
	{
		x_ = other.getX();
		y_ = other.getY();
		z_ = other.getZ();
	}

	bool CJTVector::isParallel(const CJTVector& otherVector) const
	{
		double a = y_ * otherVector.getZ() - z_ * otherVector.getY();
		double b = z_ * otherVector.getX() - x_ * otherVector.getZ();
		double c = x_ * otherVector.getY() - y_ * otherVector.getX();

		if (abs(a) > precision_) { return false; }
		if (abs(b) > precision_) { return false; }
		if (abs(c) > precision_) { return false; }

		return true;
	}

	double CJTVector::magnitude() const
	{
		return sqrt(pow(x_, 2) + pow(y_, 2) + pow(z_, 2));
	}
	
	CJTPoint::CJTPoint(double x, double y, double z)
	{
		x_ = static_cast<int64_t>(x / precision_);
		y_ = static_cast<int64_t>(y / precision_);
		z_ = static_cast<int64_t>(z / precision_);
	}

	std::array<double, 3> CJTPoint::getCoordinates() const
	{
		return { 
			static_cast<double>(x_)* precision_, 
			static_cast<double>(y_)* precision_,
			static_cast<double>(z_)* precision_
		};
	}

	double CJTPoint::getX() const
	{
		return static_cast<double>(x_) * precision_;
	}

	double CJTPoint::getY() const
	{
		return static_cast<double>(y_) * precision_;
	}

	double CJTPoint::getZ() const
	{
		return static_cast<double>(z_) * precision_;
	}

	void CJTPoint::print() const
	{
		std::cout << "{" << static_cast<double>(x_) << ", " << static_cast<double>(y_) << ", " << static_cast<double>(z_) << "}\n";
	}

	std::vector<std::string> jsonToStringVector(const json& jsonObject, const std::string& filterString)
	{
		json filteredJson = jsonObject[filterString];
		if (filteredJson.type() != nlohmann::detail::value_t::array)
		{
			return {};
		}

		std::vector<std::string> outputVec;

		for (json parentName : filteredJson)
		{
			if (!parentName.is_string()) { continue; }
			outputVec.emplace_back(parentName);
		}
		return outputVec;
	}


	std::string buildingTypeToString(Building_Type bType) {
		switch (bType)
		{
		case CJT::Building_Type::none:
			return "none";
		case CJT::Building_Type::Bridge:
			return "Bridge";
		case CJT::Building_Type::Building:
			return "Building";
		case CJT::Building_Type::CityFurniture:
			return "CityFurniture";
		case CJT::Building_Type::CityObjectGroup:
			return "CityObjectGroup";
		case CJT::Building_Type::LandUse:
			return "LandUse";
		case CJT::Building_Type::OtherConstruction:
			return "OtherConstruction";
		case CJT::Building_Type::PlantCover:
			return "PlantCover";
		case CJT::Building_Type::SolitaryVegetationObject:
			return "SolitaryVegetationObject";
		case CJT::Building_Type::TINRelief:
			return "TINRelief";
		case CJT::Building_Type::TransporationSquare:
			return "TransporationSquare";
		case CJT::Building_Type::Railway:
			return "Railway";
		case CJT::Building_Type::Road:
			return "Road";
		case CJT::Building_Type::Tunnel:
			return "Tunnel";
		case CJT::Building_Type::WaterBody:
			return "WaterBody";
		case CJT::Building_Type::Waterway:
			return "Waterway";
		case CJT::Building_Type::p_Extenstion:
			return "+Extenstion";
		case CJT::Building_Type::BridgePart:
			return "BridgePart";
		case CJT::Building_Type::BridgeInstallation:
			return "BridgeInstallation";
		case CJT::Building_Type::BridgeConstructiveElement:
			return "BridgeConstructiveElement";
		case CJT::Building_Type::BridgeRoom:
			return "BridgeRoom";
		case CJT::Building_Type::BridgeFurniture:
			return "BridgeFurniture";
		case CJT::Building_Type::BuildingPart:
			return "BuildingPart";
		case CJT::Building_Type::BuildingInstallation:
			return "BuildingInstallation";
		case CJT::Building_Type::BuildingConstructiveElement:
			return "BuildingConstructiveElement";
		case CJT::Building_Type::BuildingFurniture:
			return "BuildingFurniture";
		case CJT::Building_Type::BuildingStorey:
			return "BuildingStorey";
		case CJT::Building_Type::BuildingRoom:
			return "BuildingRoom";
		case CJT::Building_Type::BuildingUnit:
			return "BuildingUnit";
		case CJT::Building_Type::TunnelPart:
			return "TunnelPart";
		case CJT::Building_Type::TunnelInstallation:
			return "TunnelInstallation";
		case CJT::Building_Type::TunnelConstructiveElement:
			return "TunnelConstructiveElement";
		case CJT::Building_Type::TunnelHollowSpace:
			return "TunnelHollowSpace";
		case CJT::Building_Type::TunnelFurniture:
			return "TunnelFurniture";
		default:
			return "none";
		}
	}

	Building_Type stringToBuildingType(std::string stringType) {
		return Building_Type_Map()[stringType];
	}

	std::string roleToString(PoC_role roleEnum) {
		switch (roleEnum)
		{
		case CJT::PoC_role::none:
			return "none";
		case CJT::PoC_role::resourceProvider:
			return "resourceProvider";
		case CJT::PoC_role::custodian:
			return "custodian";
		case CJT::PoC_role::owner:
			return "owner";
		case CJT::PoC_role::user:
			return "user";
		case CJT::PoC_role::distributor:
			return "distributor";
		case CJT::PoC_role::originator:
			return "originator";
		case CJT::PoC_role::pointOfContact:
			return "pointOfContact";
		case CJT::PoC_role::principalInvestigator:
			return "principalInvestigator";
		case CJT::PoC_role::processor:
			return "processor";
		case CJT::PoC_role::publisher:
			return "publisher";
		case CJT::PoC_role::author:
			return "author";
		case CJT::PoC_role::sponsor:
			return "sponsor";
		case CJT::PoC_role::coauthor:
			return "coauthor";
		case CJT::PoC_role::collaborator:
			return "collaborator";
		case CJT::PoC_role::editor:
			return "editor";
		case CJT::PoC_role::mediator:
			return "mediator";
		case CJT::PoC_role::rightsHolder:
			return "rightsHolder";
		case CJT::PoC_role::contributor:
			return "contributor";
		case CJT::PoC_role::funder:
			return "funder";
		case CJT::PoC_role::stakeholder:
			return "stakeholder";
		default:
			return "none";
		}
	}

	PoC_role stringToPoCRole(std::string stringRole) {
		return PoC_role_Map()[stringRole];
	}

	std::string	contactTypeToString(PoC_type roleType) {
		switch (roleType)
		{
		case CJT::PoC_type::none:
			return "none";
		case CJT::PoC_type::individual:
			return "individual";
		case CJT::PoC_type::organization:
			return "organization";
		default:
			return "none";
		}
	}

	PoC_type stringToContactType(std::string stringType) {
		return PoC_type_Map()[stringType];
	}

	ObjectTransformation::ObjectTransformation(const json& transformationJson)
	{
		auto scaler = transformationJson.at("scale");
		auto translater = transformationJson.at("translate");

		xScale_ = scaler[0];
		yScale_ = scaler[1];
		zScale_ = scaler[2];

		xTrans_ = translater[0];
		yTrans_ = translater[1];
		zTrans_ = translater[2];
	}

	std::array<double, 3> ObjectTransformation::getTranslation() const
	{
		return { xTrans_ , yTrans_, zTrans_ };
	}

	std::array<double, 3> ObjectTransformation::getScale() const
	{
		return { xScale_ , yScale_, zScale_ };
	}

	void ObjectTransformation::setScale(double scale)
	{
		xScale_ = scale;
		yScale_ = scale;
		zScale_ = scale;
	}

	bool MaterialObject::checkArrayValidity(const std::array<float, 3>& a) const
	{
		for (size_t i = 0; i < a.size(); i++)
		{
			if (a[i] == -1)
			{
				return false;
			}
		}
		return true;
	}

	MaterialObject::MaterialObject(const json& materialJson)
	{
		if (materialJson.contains("name")) { name_ = materialJson["name"]; }
		if (materialJson.contains("ambientIntensity")) { ambientIntensity_ = materialJson["ambientIntensity"]; }
		if (materialJson.contains("diffuseColor")) { diffuseColor_ = materialJson["diffuseColor"]; }
		if (materialJson.contains("emissiveColor")) { emissiveColor_ = materialJson["emissiveColor"]; }
		if (materialJson.contains("specularColor")) { specularColor_ = materialJson["specularColor"]; }
		if (materialJson.contains("shininess")) { shininess_ = materialJson["shininess"]; }
		if (materialJson.contains("transparency")) { transparency_ = materialJson["transparency"]; }
		if (materialJson.contains("isSmooth")) { isSmooth_ = materialJson["isSmooth"]; }
	}

	MaterialObject::MaterialObject(
		const std::string& name,
		float ambientIntensity,
		const std::array<float, 3>& diffuseColor,
		const std::array<float, 3>& emissiveColor,
		const std::array<float, 3>& specularColor,
		float shininess,
		float transparency,
		bool isSmooth
	)
	{
		name_ = name;
		ambientIntensity_ = ambientIntensity;
		diffuseColor_ = diffuseColor;
		emissiveColor_ = emissiveColor;
		specularColor_ = specularColor;
		shininess_ = shininess;
		transparency_ = transparency;
		isSmooth_ = isSmooth;
	}

	MaterialObject::MaterialObject(
		const std::string& name,
		float ambientIntensity,
		const std::array<float, 3>& diffuseColor
	)
	{
		name_ = name;
		ambientIntensity_ = ambientIntensity;
		diffuseColor_ = diffuseColor;
	}

	MaterialObject::MaterialObject(const MaterialObject& other)
	{
		MaterialObject tempOther = other;

		name_ = tempOther.getName();
		ambientIntensity_ = tempOther.getAmbientIntensity();
		diffuseColor_ = tempOther.getDiffuseColor();
		emissiveColor_ = tempOther.getEmissiveColor();
		specularColor_ = tempOther.getSpecularColor();
		shininess_ = tempOther.getShininess();
		transparency_ = tempOther.getTransparency();
		isSmooth_ = tempOther.isSmooth_;
	}

	bool MaterialObject::hasName() const
	{
		if (name_ == ""){ return false; }
		return true;
	}

	bool MaterialObject::hasAmbientIntensity() const
	{
		if (ambientIntensity_ == -1) { return false; }
		return true;
	}

	bool MaterialObject::hasDiffuseColor() const
	{
		return checkArrayValidity(diffuseColor_);
	}

	bool MaterialObject::hasEmissiveColor() const
	{
		return checkArrayValidity(emissiveColor_);
	}

	bool MaterialObject::hasSpecularColor() const
	{
		return checkArrayValidity(specularColor_);
	}

	bool MaterialObject::hasShininess() const
	{
		if (shininess_ == -1) { return false; };
		return true;
	}

	bool MaterialObject::hasTransparency() const
	{
		if (transparency_ == -1) { return false; };
		return true;
	}

	bool TextureObject::checkStringValidity(std::string a) const
	{
		if (a == "") { return false; }
		return true;
	}

	TextureObject::TextureObject(const json& textureJson)
	{
		if (textureJson.contains("type")) { type_ = textureJson["type"]; }
		if (textureJson.contains("image")) 
		{ 
			image_ = textureJson["image"]; 
			// create a name for easy access. 
			std::filesystem::path imagePath = image_;
			name_ = imagePath.filename().string();
		}
		if (textureJson.contains("wrapMode")) { wrapMode_ = textureJson["wrapMode"]; }
		if (textureJson.contains("textureType")) { type_ = textureJson["textureType"]; }
		if (textureJson.contains("borderColor")) { borderColor_ = textureJson["borderColor"]; }
	}

	bool TextureObject::hasName() const
	{
		return checkStringValidity(name_);
	}

	bool TextureObject::hasType() const
	{
		return checkStringValidity(type_);
	}

	bool TextureObject::hasImage() const 
	{
		return checkStringValidity(image_);
	}

	bool TextureObject::hasWrapmode() const
	{
		return checkStringValidity(wrapMode_);
	}

	bool TextureObject::hasBorderColor() const
	{
		for (size_t i = 0; i < borderColor_.size(); i++)
		{
			if (borderColor_[i] == -1)
			{
				return false;
			}
		}
		return true;
	}


	void AppearanceObject::addMaterial(MaterialObject obb) {
		int matIdx = (int) materials_.size();
		obb.setIdx(matIdx);
		materials_.emplace_back(obb);
	}

	void AppearanceObject::addTexture(TextureObject obb) {
		int textIdx = (int) textures_.size();
		obb.setIdx(textIdx);
		textures_.emplace_back(obb);
	}

	bool CJTPoint::isEqual(const CJTPoint& other) const
	{
		if (x_ != other.getIntX()) { return false; }
		if (y_ != other.getIntY()) { return false; }
		if (z_ != other.getIntZ()) { return false; }
		return true;
	}

	bool CJTPoint::operator!=(CJTPoint other) const
	{
		return !isEqual(other);
	}

	bool CJTPoint::operator<(CJTPoint other) const
	{
		if (x_ + y_ + z_ < other.x_ + other.y_ + other.z_)
		{
			return true;
		}
		return false;
	}

	CJTPoint CJTPoint::operator-(CJTPoint other) const
	{
		return CJTPoint(
			x_ - other.getIntX(),
			y_ - other.getIntY(),
			z_ - other.getIntZ()
		);
	}


	PointOfContactObject::PointOfContactObject(
		const std::string& contactName,
		const PoC_type& contactType,
		const PoC_role& role,
		const std::string& phone,
		const std::string& website,
		const std::string& address)
	{
		contactName_ = contactName;
		contactType_ = contactType;
		role_ = role;
		phone_ = phone;
		website_ = website;
		address_ = address;
	}

	PointOfContactObject::PointOfContactObject(const json& pointOfContact)
	{
		for (auto obb = pointOfContact.begin(); obb != pointOfContact.end(); ++obb)
		{
			std::string k = obb.key();

			if (k == "contactName") { contactName_ = obb.value(); }
			else if (k == "contactType") { contactType_ = stringToContactType(obb.value()); } // TODO: make less crash prone
			else if (k == "contactType") { role_ = stringToPoCRole(obb.value()); }
			else if (k == "phone") { phone_ = obb.value(); }
			else if (k == "website") { website_ = obb.value(); }
			else if (k == "address") { address_ = obb.value(); }
			else { additionalData_.emplace(k, obb.value()); }
		}
	}

	json PointOfContactObject::getData() const
	{
		json outputJson;
		if (contactName_.size() != 0) { outputJson.emplace("contactName", contactName_); }
		if (contactType_ != PoC_type::none) { outputJson.emplace("contactType", contactTypeToString(contactType_)); }
		if (role_ != PoC_role::none) { outputJson.emplace("role", roleToString(role_)); }
		if (phone_.size() != 0) { outputJson.emplace("phone", phone_); }
		if (website_.size() != 0) { outputJson.emplace("website", website_); }
		if (address_.size() != 0) { outputJson.emplace("address", address_); }
		if (additionalData_.size() != 0) {
			for (auto obb = additionalData_.begin(); obb != additionalData_.end(); ++obb)
			{
				outputJson.emplace(obb.key(), obb.value());
			}
		}

		return outputJson;
	}
	metaDataObject::metaDataObject(
		const std::tuple<CJTPoint, CJTPoint>& geographicalExtent,
		const std::string& identifier,
		const PointOfContactObject& pointOfContact,
		const std::string& referenceDate,
		const std::string& referenceSystem,
		const std::string& title,
		const std::map<std::string, std::string>& additionalData
	)
	{
		geographicalExtent_ = geographicalExtent;
		identifier_ = identifier;
		pointOfContact_ = pointOfContact;
		referenceDate_ = referenceDate;
		referenceSystem_ = referenceSystem;
		title_ = title;
		additionalData_ = additionalData;
	}

	metaDataObject::metaDataObject(const json& metaData)
	{
		for (auto obb = metaData.begin(); obb != metaData.end(); ++obb)
		{
			std::string k = obb.key();

			if (k == "geographicalExtent")
			{
				auto geoExtend = obb.value();
				geographicalExtent_ = {
					CJTPoint(
						geoExtend[0],
						geoExtend[1],
						geoExtend[2]),
					CJTPoint(
						geoExtend[3],
						geoExtend[4],
						geoExtend[5]) };
			}
			else if (k == "identifier") { identifier_ = obb.value(); }
			else if (k == "referenceSystem") { referenceSystem_ = obb.value(); }
			else if (k == "referenceDate") { referenceDate_ = obb.value(); }
			else if (k == "referenceSystem") { referenceSystem_ = obb.value(); }
			else if (k == "title") { title_ = obb.value(); }
			else if (k == "datasetPointOfContact") { 
				PointOfContactObject pointofcontact(obb.value());
				pointOfContact_ = pointofcontact;
			}
			else { additionalData_.emplace(k, obb.value()); }
		}
	}

	json metaDataObject::getData() const
	{
		json outputJson;

		if (std::get<0>(geographicalExtent_) != std::get<1>(geographicalExtent_))
		{
			std::vector<double> formExtent;
			CJTPoint p1 = std::get<0>(geographicalExtent_);
			CJTPoint p2 = std::get<1>(geographicalExtent_);

			formExtent.emplace_back(p1.getX());
			formExtent.emplace_back(p1.getY());
			formExtent.emplace_back(p1.getZ());

			formExtent.emplace_back(p2.getX());
			formExtent.emplace_back(p2.getY());
			formExtent.emplace_back(p2.getZ());

			outputJson.emplace("geographicalExtent", formExtent);
		}
		if (identifier_.size() != 0) { outputJson.emplace("identifier", identifier_); }
		if (referenceDate_.size() != 0) { outputJson.emplace("referenceDate", referenceDate_); }
		if (referenceSystem_.size() != 0) { outputJson.emplace("referenceSystem", referenceSystem_); }
		if (title_.size() != 0) { outputJson.emplace("title", title_); }
		if (additionalData_.size() != 0) { 
			for (auto obb = additionalData_.begin(); obb != additionalData_.end(); ++obb)
			{
				outputJson.emplace(obb.key(), obb.value());
			}
		}
		
		json pJson = pointOfContact_.getData();
		if (pJson.size() != 0)
		{
			outputJson.emplace("pointOfContact", pJson);
		}

		return outputJson;
	}

	CJTPoint metaDataObject::getExtend(int idx)
	{
		if (idx == 0) { return std::get<0>(geographicalExtent_); }
		else if (idx == 1) { return std::get<1>(geographicalExtent_); }
		else { 
			std::cout << "no point available with idx: " << idx << std::endl; 
			return CJTPoint(0, 0, 0);
		}
	}

	bool metaDataObject::checkInfo()
	{
		if (std::get<0>(geographicalExtent_) != std::get<1>(geographicalExtent_)) { return true; }
		if (identifier_.size() > 0) { return true; };
		if (referenceDate_.size() > 0) { return true; };
		if (referenceSystem_.size() > 0) { return true; };
		if (title_.size() > 0) { return true; };
		if (additionalData_.size() > 0) { return true; };
		//if (getPointOfContactPtr() != nullptr)
		//{	
		//	if (!getPointOfContactPtr()->getData().is_null()) { return true; }
		//}
		// TODO: check this
		return false;
	}

	void metaDataObject::setExtend(const CJTPoint& minPoint, const CJTPoint& maxPoint)
	{
		auto minPointVec = minPoint.getCoordinates();
		auto maxPointVec = maxPoint.getCoordinates();

		for (size_t i = 0; i < 3; i++)
		{
			if (minPointVec[i] > maxPointVec[i])
			{
				std::cout << "minpoint that does not behave like a minpoint is ignored" << std::endl;
				return;
			}
		}

		geographicalExtent_ = std::tuple<CJTPoint, CJTPoint>(minPoint, maxPoint);
	}

	void metaDataObject::addAdditionalData(const json& addData, bool overRide)
	{
		for (auto obb = addData.begin(); obb != addData.end(); ++obb)
		{
			std::string k = obb.key();

			if (additionalData_.contains(k) && !overRide)
			{
				continue;
			}
			if (additionalData_.contains(k))
			{
				additionalData_[k] = obb.value();
				continue;
			}
			additionalData_.emplace(k, obb.value());
		}
	}

	void metaDataObject::removeAdditionalData(const std::string& keyName)
	{
		if (additionalData_.contains(keyName))
		{
			additionalData_.erase(keyName);
		}
	}

	GeoObject::GeoObject(const json& boundaries, const std::string& lod, const json& surfaceData, const json& surfaceTypeValues, const std::string& type)
	{
		boundaries_ = boundaries;
		lod_ = lod;
		surfaceData_ = surfaceData;
		surfaceTypeValues_ = surfaceTypeValues;
		type_ = type;
	}

	GeoObject::GeoObject(const json& boundaries, const std::string& lod, const std::string& type)
	{
		boundaries_ = boundaries;
		lod_ = lod;
		type_ = type;

		surfaceData_ = {};
		surfaceTypeValues_ = {};
	}

	GeoObject::GeoObject()
	{
		boundaries_ = {};
		lod_ = "";
		surfaceData_ = {};
		surfaceTypeValues_ = {};
		type_ = "";
	}


	void GeoObject::clearSurfaceData(bool clearTypes) {
		surfaceData_.clear();
		if (!clearTypes) { return; }
		surfaceTypeValues_.clear();
	}

	void GeoObject::appendSurfaceData(const std::map<std::string, std::string>& surfaceData) {
		surfaceData_.emplace_back(surfaceData);
	}

	void GeoObject::appendSurfaceData(const std::map<std::string, int>& surfaceData) {
		surfaceData_.emplace_back(surfaceData);
	}

	void GeoObject::appendSurfaceData(const std::map<std::string, double>& surfaceData) {
		surfaceData_.emplace_back(surfaceData);
	}

	void GeoObject::appendSurfaceData(const nlohmann::json& surfaceData)
	{
		surfaceData_.emplace_back(surfaceData);
	}

	void GeoObject::setSurfaceData(const std::vector<json>& surfaceData)
	{
		surfaceData_.clear();
		for (const json& jsonObject : surfaceData)
		{
			surfaceData_.emplace_back(jsonObject);
		}
		return;
	}

	void GeoObject::setSurfaceData(const json& surfaceDataJson)
	{
		surfaceData_ = surfaceDataJson;
	}

	void GeoObject::setSurfaceTypeValue(int idx, int ref) {
		if (type_ == "Solid")
		{
			if (surfaceTypeValues_[0].size() <= idx ) { return; }
			surfaceTypeValues_[0][idx] = ref;
			return;
		}
		
		if (surfaceTypeValues_.size() < idx - 1) { return; }
		surfaceTypeValues_[idx] = ref;
	}


	void GeoObject::setSurfaceTypeValues(const std::vector<int>& references) {
		if (type_ == "Solid")
		{
			if (surfaceTypeValues_.size() == 0)
			{
				surfaceTypeValues_.emplace_back(json());
			}
			surfaceTypeValues_[0] = references;
		}
		else {
			surfaceTypeValues_ = references;
		}
	}

	void GeoObject::appendSurfaceTypeValue(int ref) {
		if (type_ == "Solid")
		{
			if (surfaceTypeValues_.size() == 0)
			{
				surfaceTypeValues_.emplace_back(json());
			}
			surfaceTypeValues_[0].emplace_back(ref);
		}
		else {
			surfaceTypeValues_.emplace_back(ref);
		}
	}

	bool CityCollection::isValid(const json& jsonData) {
		// TODO add validator library
		if (!jsonData.contains("CityObjects") || !jsonData.contains("version") || !jsonData.contains("transform") || !jsonData.contains("vertices"))
		{
			return false;
		};

		auto transformData = jsonData["transform"];
		if (!transformData.contains("scale") || !transformData.contains("translate"))
		{
			return false;
		}

		auto version = jsonData["version"];
		if (version != "1.1" && version != "1.0")
		{
			return false;
		}
		return true;
	}

	ObjectTransformation CityCollection::fetchTransformation(const json& transJson)
	{		
		ObjectTransformation transformation(transJson);

		return transformation;
	}

	CityObject::CityObject()
	{
		name_ = "";
		type_ = Building_Type::none;

		geometry_ = {};

		hasGeo_ = false;
		isParent_ = false;
		isChild_ = false;
		hasAttributes_ = false;

		attributes_ = {};
		parentList_ = {};
		childList_ = {};

	}

	CityObject::CityObject(
		const std::string& name,
		const Building_Type& type
	)
	{
		name_ = name;
		type_ = type;

		hasGeo_ = false;
		isParent_ = false;
		isChild_ = false;
		hasAttributes_ = false;

		attributes_ = {};
		parentList_ = {};
		childList_ = {};
	}

	CityObject::CityObject(
		const std::string& name,
		const Building_Type& type,
		const json& attributes,
		const std::vector<std::string>& parentList,
		const std::vector<std::string>& childList)
	{
		name_ = name;
		type_ = type;

		if (attributes.size() > 0)
		{
			hasAttributes_ = true;
			attributes_ = attributes;
		}
		else
		{
			hasAttributes_ = false;
			attributes_ = {};
		}

		if (parentList.size() > 0)
		{
			isChild_ = true;
			parentList_ = parentList;
		}
		else
		{
			isChild_ = false;
			parentList_ = {};
		}

		if (childList.size() > 0)
		{
			isParent_ = true;
			childList_ = childList;
		}
		else
		{
			isParent_ = false;
			childList_ = {};
		}
	}

	std::vector<float> CityObject::getLoD()
	{
		if (geometry_.size() < 1)
		{
			return {};
		}

		std::vector<float> loDList = {};
		for (size_t i = 0; i < geometry_.size(); i++)
		{
			float lod = std::stof(geometry_[i].getLoD());

			if (!std::count(loDList.begin(), loDList.end(), lod))
			{
				loDList.emplace_back(lod);
			}
		}
		std::sort(loDList.begin(), loDList.end());

		return loDList;
	}

	void CityObject::addAttributes(const nlohmann::json& attributes, bool overwrite)
	{
		for (auto pair = attributes.begin(); pair != attributes.end(); ++pair)
		{
			addAttribute(pair.key(), pair.value(), overwrite);
		}
	}

	void CityObject::removeAttribute(const std::string& keyName)
	{
		if (!attributes_.contains(keyName))
		{
			std::cout << "key: " + keyName << " cannot be found in object " + name_ << std::endl;
			return;
		}
		attributes_.erase(keyName);
	}

	void CityObject::removeAttribute(const std::vector<std::string>& keyNames)
	{		
		for (size_t i = 0; i < keyNames.size(); i++)
		{
			removeAttribute(keyNames[i]);
		}
	}

	void CityObject::clearAttributes()
	{
		attributes_ = {}; 
		hasAttributes_ = false;
	}

	void CityObject::addGeoObject(const GeoObject& geom)
	{
		geometry_.emplace_back(geom);
		hasGeo_ = true;
	}

	const std::vector<GeoObject>& CityObject::getGeoObjectList()
	{
		return geometry_;
	}

	std::vector<GeoObject*> CityObject::getGeoObjectsPtr()
	{
		std::vector<GeoObject*> geoObjectList;
		for (size_t i = 0; i < geometry_.size(); i++)
		{
			geoObjectList.emplace_back(&geometry_[i]);
			
		}
		return geoObjectList;
	}

	std::vector<GeoObject*> CityObject::getGeoObjectsPtr(const std::string& lod)
	{
		std::vector<GeoObject*> geoObjectList;
		for (size_t i = 0; i < geometry_.size(); i++)
		{
			if (geometry_[i].getLoD() == lod)
			{
				geoObjectList.emplace_back(&geometry_[i]);
			}
		}
		return geoObjectList;
	}

	void CityObject::addParent(CityObject* parentObject)
	{
		std::string parentName = parentObject->getName();

		if (std::find(parentList_.begin(), parentList_.end(), parentName) == parentList_.end()) {
			parentList_.emplace_back(parentName);
			parentObject->childList_.emplace_back(getName());
		}
	}

	void CityObject::setParent(const std::vector<std::string>& parentNames)
	{
		parentList_ = parentNames;
	}

	void CityObject::removeParent(CityObject* removeableObject)
	{
		std::string parentName = removeableObject->getName();
		int loc = findIdxVector(parentList_, parentName);
		if (loc != -1) { parentList_.erase(parentList_.begin() + loc); }
		else { return; }

		std::vector<std::string>* otherChildList = removeableObject->getChildrenPtr();
		loc = findIdxVector(*otherChildList, getName());
		if (loc != -1) { otherChildList->erase(otherChildList->begin() + loc); }

	}

	void CityObject::addChild(CityObject* childObject)
	{
		std::string childName = childObject->getName();

		if (std::find(childList_.begin(), childList_.end(), childName) == childList_.end()) {
			childList_.emplace_back(childObject->getName());
			childObject->parentList_.emplace_back(getName());
		}
	}

	void CityObject::setChild(const std::vector<std::string>& childNames)
	{
		childList_ = childNames;
	}

	void CityObject::removeChild(CityObject* removeableObject)
	{
		std::string childName = removeableObject->getName();
		int loc = findIdxVector(childList_, childName);
		if (loc != -1) { childList_.erase(childList_.begin() + loc); }
		else { return; }

		std::vector<std::string>* otherParentList = removeableObject->getParentsPtr();
		loc = findIdxVector(*otherParentList, getName());
		if (loc != -1) { otherParentList->erase(otherParentList->begin() + loc); }
	}

	void CityCollection::fetchPoints(const json& pointJson)
	{
		std::array<double, 3> scaler = objectTransformation_.getScale();

		for (auto point = pointJson.begin(); point != pointJson.end(); ++point)
		{
			auto coord = point.value();
			CJTPoint currentCJP = CJTPoint((double)coord[0] * scaler[0], (double)coord[1] * scaler[1], (double)coord[2] * scaler[2]);

			indx2VerticesMap_.emplace(static_cast<int>(indx2VerticesMap_.size()), currentCJP);
			if (vertices2IndxMap_.find(currentCJP) == vertices2IndxMap_.end())
			{
				vertices2IndxMap_.emplace(currentCJP, static_cast<int>(vertices2IndxMap_.size()));
			}
		}
		return;
	}

	std::map<std::string, CityObject> CityCollection::fetchCityObjects(const json& cityObjects)
	{
		std::map<std::string, CityObject> collection;

		for (auto cityObject = cityObjects.begin(); cityObject != cityObjects.end(); ++cityObject)
		{
			std::string objectName = cityObject.key();
			json attributes = {};
			std::vector<std::string> parents = {};
			std::vector<std::string> children = {};

			json objectValue = cityObject.value();
			if (objectValue.contains("attributes")) { attributes = objectValue["attributes"]; }
			if (objectValue.contains("parents")) { parents = jsonToStringVector(objectValue, "parents");}
			if (objectValue.contains("children")) { children = jsonToStringVector(objectValue, "children"); }

			CityObject CCityObject = CityObject(
				objectName, 
				stringToBuildingType(objectValue["type"]), //TODO: make less crash prone and more effective
				attributes,
				parents,
				children
			);

			auto geoObjects = objectValue["geometry"];

			if (geoObjects.size() == 0)
			{
				collection.emplace(objectName, CCityObject);
				continue;
			}

			for (auto geoObject = geoObjects.begin(); geoObject != geoObjects.end(); ++geoObject)
			{
				auto geoValue = geoObject.value();

				std::string geoType = "";
				json boundaries = {};
				std::string lod = "" ;
				json semanticValues = {};
				json surfaceData = {};
				std::vector<std::string> parentList = {};
				std::vector<std::string> childList = {};
				
				if (geoValue.contains("type")) { geoType = geoValue["type"]; }
				if (geoValue.contains("boundaries")) { boundaries = geoValue["boundaries"]; }
				if (geoValue.contains("lod")) 
				{ 
					if (geoValue["lod"].type() == json::value_t::string)
					{
						lod = geoValue["lod"];
					}
					else
					{
						double doubleLoD = geoValue["lod"];

						if (doubleLoD == 0) { lod = "0"; }
						else if (doubleLoD == 0.1) { lod = "0.1"; }
						else if (doubleLoD == 0.2) { lod = "0.2"; }
						else if (doubleLoD == 0.3) { lod = "0.3"; }
						else if (doubleLoD == 0.4) { lod = "0.4"; }
						else if (doubleLoD == 1) { lod = "1"; }
						else if (doubleLoD == 1.1) { lod = "1.1"; }
						else if (doubleLoD == 1.2) { lod = "1.2"; }
						else if (doubleLoD == 1.3) { lod = "1.3"; }
						else if (doubleLoD == 1.4) { lod = "1.4"; }
						else if (doubleLoD == 2) { lod = "2"; }
						else if (doubleLoD == 2.1) { lod = "2.1"; }
						else if (doubleLoD == 2.2) { lod = "2.2"; }
						else if (doubleLoD == 2.3) { lod = "2.3"; }
						else if (doubleLoD == 2.4) { lod = "2.4"; }
					}
				}
				if (geoValue.contains("semantics")) 
				{ 
					json semanticData = geoValue["semantics"];
					if (semanticData.contains("values")) { semanticValues = semanticData["values"]; }
					if (semanticData.contains("surfaces")) { surfaceData = semanticData["surfaces"]; }

				}
				GeoObject geoObjectP = GeoObject(
					boundaries,
					lod,
					surfaceData,
					semanticValues,
					geoType
				);

				CCityObject.addGeoObject(geoObjectP);
			}
			collection.emplace(objectName, CCityObject);
		}
		return collection;
	}

	AppearanceObject CityCollection::fetchAppearance(const json& AppearanceJson)
	{
		AppearanceObject newAppearanceObject;
		if (AppearanceJson.contains("materials"))
		{
			json materials = AppearanceJson.at("materials");
			for (size_t i = 0; i < materials.size(); i++)
			{
				newAppearanceObject.addMaterial(MaterialObject(materials[i]));
			}
		}

		if (AppearanceJson.contains("textures"))
		{
			json textures = AppearanceJson.at("textures");
			for (size_t i = 0; i < textures.size(); i++)
			{
				newAppearanceObject.addTexture(TextureObject(textures[i]));
			}
		}


		return newAppearanceObject;
	}
	
	CityCollection::CityCollection()
	{
		double precision = 1e-6;
		precision_ = precision;
		CJTVector::setPrecision(precision);
		CJTPoint::setPrecision(precision);
		return;
	}

	CityCollection::CityCollection(double precision)
	{
		precision_ = precision;
		CJTVector::setPrecision(precision);
		CJTPoint::setPrecision(precision);
		return;
	}

	bool CityCollection::parseJSON(const std::string& filePath, bool silent)
	{
		// set initial booleans
		isSilent_ = silent;
		bool success = true;

		if (!isSilent_)
		{
			std::cout << "===========================" << std::endl;
			std::cout << "Parsing file : " << filePath << std::endl;
		}

		// parse json 
		std::ifstream f(filePath);
		json completeData = json::parse(f);

		// check if valid
		if (!isValid(completeData))
		{
			if (!isSilent_)
			{		
				std::cout << "File: '" + filePath + "' is invalid!" << std::endl;
			}
			return false;
		}
		else if (!isSilent_)
		{
			std::cout << "File: '" + filePath + "' is valid!" << std::endl;
		}

		// get complete list of all the present vertices
		objectTransformation_ = fetchTransformation(completeData["transform"]);
		fetchPoints(completeData["vertices"]);
		//TODO: fix this

		if (!isSilent_)
		{
			std::cout << "Loaded " << indx2VerticesMap_.size() << " vertices of which " << vertices2IndxMap_.size() << " unique vertices" << std::endl;
		}

		cityObjects_ = fetchCityObjects(completeData["CityObjects"]);

		if (!isSilent_)
		{
			std::cout << "Loaded " << cityObjects_.size() << " City Objects" << std::endl;
		}

		appearance_ = fetchAppearance(completeData["appearance"]);

		if (!isSilent_)
		{
			std::cout << "Loaded " << appearance_->getMaterialSize() << " material objects" << std::endl;
			std::cout << "Loaded " << appearance_->getTextureSize() << " texture objects" << std::endl;
		}

		if (!isSilent_)
		{
			if (vertices2IndxMap_.size() != 0 && cityObjects_.size() != 0)
			{
				std::cout << "JSON Loaded succesfully" << std::endl;
			}
			else {
				std::cout << "JSON has not been loaded succesfully" << std::endl;
			}
		}

		version_ = completeData["version"];
		metaData_ = std::make_optional<metaDataObject>(metaDataObject(completeData["metadata"]));

		if (!isSilent_)
		{
			std::cout << "Success" << std::endl;
		}

		return success;
	}


	bool CityCollection::dumpJson(const std::string& filePath)
	{
		if (!isSilent_)
		{
			std::cout << "===========================" << std::endl;
			std::cout << "Writing data to: " << filePath << std::endl;
		}

		if (version_ != "1.1" && version_ != "1.0") { std::cout << "only cityJSON 1.0 and 1.1 supported" << std::endl; }

		json newFile;
		// metdata collection
		std::pair fileType = { "type", "CityJSON" };
		std::pair version = { "version", version_ };

		bool stringLoD = true;

		if (version_ == "1.0") { stringLoD = false; }

		newFile.emplace(fileType);
		newFile.emplace(version);

		if (metaData_.has_value() && metaData_->checkInfo())
		{
			newFile.emplace("metadata", metaData_->getData());
		}

		// transformation data collection
		std::array<double,3> scalingdata = objectTransformation_.getScale();
		std::array<double, 3> translatordata = objectTransformation_.getTranslation();
		std::pair scaler { "scale", std::vector<double>(
			{
				scalingdata[0],
				scalingdata[1],
				scalingdata[2]
			}
		) };

		std::pair translator{ "translate", std::vector<double>(
			{
				translatordata[0],
				translatordata[1],
				translatordata[2]
			}
		) };

		std::map transform {scaler, translator};
		std::pair transformer{ "transform", transform };
		newFile.emplace(transformer);

		// offload vertices
		std::vector<std::array<int, 3>> vertList(indx2VerticesMap_.size());

		for (const auto& [indx, currentVert] : indx2VerticesMap_)
		{
			std::array<double, 3> unscaledCoords = currentVert.getCoordinates();
			std::array<int, 3> scaledCoords;

			for (size_t j = 0; j < 3; j++)
			{
				scaledCoords[j] = round(unscaledCoords[j] / scalingdata[j]);
			}
			vertList[indx] = scaledCoords;
		}
		newFile.emplace("vertices", vertList);

		// offload cityobjects
		json cityGeoCollection;
		std::map<std::string, json> objectCollection;
		for (const std::pair<std::string, CityObject>& cityObjectPair : cityObjects_)
		{
			auto currentObject = cityObjectPair.second;
			std::string objectName = currentObject.getName();
			std::string objectType = buildingTypeToString(currentObject.getType());
			std::vector<GeoObject*> geoObjectList = currentObject.getGeoObjectsPtr();
			std::map<std::string, json> cityObject;

			cityObject.emplace("type", objectType);

			if (currentObject.hasAttributes())
			{
				cityObject.emplace("attributes", currentObject.getAttributes());
			}

			// get geometry
			if (currentObject.hasGeo())
			{
				std::list<json> geoGroup;

				for (size_t i = 0; i < geoObjectList.size(); i++)
				{
					std::map<std::string, json> geoCollection;
					geoCollection.emplace("boundaries", geoObjectList[i]->getBoundaries());

					if (stringLoD)
					{
						geoCollection.emplace("lod", geoObjectList[i]->getLoD());
					}
					else
					{
						geoCollection.emplace("lod", std::stod(geoObjectList[i]->getLoD()));
					}


					geoCollection.emplace("type", geoObjectList[i]->getType());

					auto surfaceSemData = geoObjectList[i]->getSurfaceData();
					if (!surfaceSemData.is_null()) // if no surface semantic data is supplied
					{
						std::pair surfaceTypePair{ "surfaces", surfaceSemData };
						std::pair surfaceValuePair{ "values", geoObjectList[i]->getSurfaceTypeValues() };
						geoCollection.emplace("semantics", std::pair{ surfaceTypePair, surfaceValuePair });
					}
					geoGroup.emplace_back(geoCollection);
				}
				cityObject.emplace("geometry", geoGroup);
			}

			// get parents/children
			std::vector<std::string> parentList = currentObject.getParents();
			std::vector<std::string> childList = currentObject.getChildren();

			if (parentList.size())
			{
				cityObject.emplace("parents", parentList);
			}
			if (childList.size())
			{
				cityObject.emplace("children", childList);
			}

			objectCollection.emplace(objectName, cityObject);
		}

		newFile.emplace("CityObjects", objectCollection);

		// get materials
		std::vector<json> materialCollection;
		int c = 0;
		for (const MaterialObject& materialObject : getMaterialList())
		{
			json materialJson;

			if (!materialObject.hasName())
			{
				std::cout << "material at idx: " << c << " has no name!" << std::endl;
				materialJson.emplace("name", "");
			}
			else {
				materialJson.emplace("name", materialObject.getName());
			}
			if (materialObject.hasAmbientIntensity())
			{
				materialJson.emplace("ambientIntensity", materialObject.getAmbientIntensity());
			}
			if (materialObject.hasDiffuseColor())
			{
				materialJson.emplace("diffuseColor", materialObject.getDiffuseColor());
			}
			if (materialObject.hasEmissiveColor())
			{
				materialJson.emplace("emissiveColor", materialObject.getEmissiveColor());
			}
			if (materialObject.hasSpecularColor())
			{
				materialJson.emplace("specularColor", materialObject.getSpecularColor());
			}
			if (materialObject.hasShininess())
			{
				materialJson.emplace("shininess", materialObject.getShininess());
			}
			if (materialObject.hasTransparency())
			{
				materialJson.emplace("transparency", materialObject.getTransparency());
			}

			materialJson.emplace("isSmooth", materialObject.getIsSmooth());

			materialCollection.emplace_back(materialJson);
			c++;
		}

		// get textures
		std::vector<json> textureCollection;
		c = 0;
		for (const TextureObject& textureObject : getTextureList())
		{
			json textureJson;
			if (!textureObject.hasType())
			{
				std::cout << "material at idx: " << c << " has no type!" << std::endl;
				textureJson.emplace("type", "");
			}
			else
			{
				textureJson.emplace("type", textureObject.getType());
			}
			if (!textureObject.hasImage())
			{
				std::cout << "material at idx: " << c << " has no image!" << std::endl;
				textureJson.emplace("image", "");
			}
			else
			{
				textureJson.emplace("image", textureObject.getImage());
			}
			if (textureObject.hasWrapmode())
			{
				textureJson.emplace("wrapMode", textureObject.getWrapmode());
			}
			if (textureObject.hasBorderColor())
			{
				textureJson.emplace("borderColor", textureObject.getBorderColor());
			}
			textureCollection.emplace_back(textureJson);
		}

		std::map<std::string, json> appearanceCollecton;

		if (materialCollection.size() > 0) { appearanceCollecton.emplace("materials", materialCollection);}
		if (textureCollection.size() > 0) { appearanceCollecton.emplace("textures", textureCollection); }
		if (appearanceCollecton.size() > 0) { newFile.emplace("appearance", appearanceCollecton); }

		std::ofstream fileLoc;

		fileLoc.open(filePath);
		fileLoc << newFile;
		fileLoc.close();

		if (!isSilent_)
		{
			std::cout << "Success" << std::endl;
		}

		return true;
	}

	std::vector<CityObject> CityCollection::getAllCityObject() const
	{
		std::vector<CityObject> outputList;
		for (const std::pair<std::string, CityObject>& data : cityObjects_)
		{
			outputList.emplace_back(data.second);
		}
		return outputList;
	}

	bool CityCollection::containsCityObject(const std::string& obName) const
	{
		if (cityObjects_.find(obName) == cityObjects_.end()) { return false; }
		return true;
	}

	CityObject CityCollection::getCityObject(const std::string& obName) const
	{
		return cityObjects_.at(obName);
	}

	CityObject* CityCollection::getCityObjectPtr(const std::string& obName)
	{
		return &cityObjects_[obName];
	}

	std::vector<CityObject> CityCollection::getCityObject(const std::vector<std::string>& obNameList) const
	{
		std::vector<CityObject> cityObjectList;
		for (size_t i = 0; i < obNameList.size(); i++)
		{
			if (!containsCityObject(obNameList[i])) { continue; }
			auto tempCityObject = getCityObject(obNameList[i]);
			cityObjectList.emplace_back(tempCityObject);
		}
		return cityObjectList;
	}

	std::vector<CityObject*> CityCollection::getCityObjectPtr(const std::vector<std::string>& obNameList)
	{
		std::vector<CityObject*> cityObjectList;
		for (size_t i = 0; i < obNameList.size(); i++)
		{
			if (!containsCityObject(obNameList[i])) { continue; }
			auto tempCityObject = getCityObjectPtr(obNameList[i]);
			cityObjectList.emplace_back(tempCityObject);
		}
		return cityObjectList;
	}

	
	std::vector<CityObject> CityCollection::getCityObjectTyped(const Building_Type& typeName) const
	{
		std::vector<CityObject> cityObjectList;
		for (auto obb = cityObjects_.begin(); obb != cityObjects_.end(); ++obb)
		{
			if (obb->second.getType() == typeName)
			{
				cityObjectList.emplace_back(obb->second);
			}
		}
		return cityObjectList;
	}

	std::vector<CityObject*> CityCollection::getCityObjectTypedPtr(const Building_Type& typeName)
	{
		std::vector<CityObject*> cityObjectList;
		for (auto& cityObject: cityObjects_)
		{
			cityObjectList.emplace_back(&cityObject.second);
		}
		return cityObjectList;
	}

	void CityCollection::addCityObject(const CityObject& cityObject)
	{
		CityObject tempObject = cityObject;
		cityObjects_.emplace(tempObject.getName(), tempObject);
	}

	const std::vector<MaterialObject>& CityCollection::getMaterialList() const
	{
		static const std::vector<MaterialObject> empty;
		if (!appearance_.has_value())
		{
			return empty;
		}
		return appearance_->getMaterialList();
	}

	MaterialObject CityCollection::getMaterial(int idx) const
	{
		int buffer = 1;
		if (appearance_->getMaterialSize() >= idx + buffer)
		{
			return appearance_->getMaterial(idx);
		}	
		std::cout << "no material present with idx: " << idx << std::endl;
		return MaterialObject();
	}


	MaterialObject* CityCollection::getMaterialPtr(int idx) 
	{
		if (!appearance_.has_value())
		{
			return nullptr;
		}

		return appearance_->getMaterialPtr(idx);
	}

	const std::vector<TextureObject>& CityCollection::getTextureList() const
	{
		static const std::vector<TextureObject> empty;
		if (!appearance_.has_value())
		{
			return empty;
		}
		return appearance_->getTexureList(); 
	}

	TextureObject* CityCollection::getTexturePtr(int idx)
	{
		if (!appearance_.has_value())
		{
			return nullptr;
		}
		return appearance_->getTexurePtr(idx); 
	}

	
	void CityCollection::removeCityObject(const std::string& obName)
	{
		if (cityObjects_.find(obName) != cityObjects_.end())
		{
			cityObjects_.erase(obName);
		}
	}


	std::vector<CJTPoint> CityCollection::getVerices() const
	{
		std::vector<CJTPoint> pointList;
		pointList.reserve(indx2VerticesMap_.size());
		for (size_t i = 0; i < indx2VerticesMap_.size(); i++)
		{
			pointList.emplace_back(indx2VerticesMap_.at(i));
		}
		return pointList;
	}

	int CityCollection::addVertex(const CJTPoint& point, bool unique)
	{
		auto it = vertices2IndxMap_.find(point);
		if (it != vertices2IndxMap_.end())
		{
			//if (abs(point.getX() - it->first.getX()) > precision) { it->first.print(); std::cout << "\n"; }
			//if (abs(point.getY() - it->first.getY()) > precision) { it->first.print(); std::cout << "\n"; }
			//if (abs(point.getZ() - it->first.getZ()) > precision) { it->first.print(); std::cout << "\n"; }

			return it->second;
		}
		int location = static_cast<int>(vertices2IndxMap_.size());
		
		vertices2IndxMap_.emplace(point, location);
		indx2VerticesMap_.emplace(static_cast<int>(indx2VerticesMap_.size()), point);

		return location;
	}


	const std::vector<int> CityCollection::addVertex(const std::vector<CJTPoint>& pointList, bool checkUnique)
	{
		std::vector<int> locationList;
		for (size_t i = 0; i < pointList.size(); i++)
		{
			locationList.emplace_back(addVertex(pointList[i], checkUnique));
		}
		return locationList;
	}

	void CityCollection::cullDuplicatedVerices() 
	{
		if (!isSilent_)
		{	
			std::cout << "===========================" << std::endl;
			std::cout << "Culling duplicated vertices" << std::endl;
		}

		if (indx2VerticesMap_.size() == vertices2IndxMap_.size() && !isSilent_)
		{
			std::cout << "no dubs to be corrected" << std::endl;
			return;
		}

		updateIdx2VertMap();

		if (!isSilent_)
		{
			std::cout << "Succesfully corrected" << std::endl;
		}
	}

	void CityCollection::cullUnreferencedVerices()
	{
		if (!isSilent_)
		{
			std::cout << "===========================" << std::endl;
			std::cout << "Culling unreferenced vertices" << std::endl;
		}
		// a list that counts the occurances of coords
		PointMap pointOccuranceMap = vertices2IndxMap_;
		for (auto& [key, value] : pointOccuranceMap) {
			value = 0;
		}

		for (auto obb = cityObjects_.begin(); obb != cityObjects_.end(); ++obb)
		{
			CityObject currentCityObject = obb->second;

			if (!currentCityObject.hasGeo()) { continue; }

			std::vector<GeoObject*> curentGeoObjects = currentCityObject.getGeoObjectsPtr();

			for (size_t i = 0; i < curentGeoObjects.size(); i++)
			{
				GeoObject* currentGeoObject = curentGeoObjects[i];
				json boundaries = currentGeoObject->getBoundaries();
				std::vector<int> indxList = getFlatVerts(boundaries);

				for (int indx : indxList)
				{
					CJTPoint currentPoint = indx2VerticesMap_.at(indx);
					pointOccuranceMap[currentPoint] = 1;
				}
			}
		}

		bool process = false;
		for (const auto& [key, value] : pointOccuranceMap)
		{
			if (value == 0) 
			{ 
				process = true;
				break;
			}
		}

		if (!process)
		{
			if (!isSilent_)
			{
				std::cout << "No unreferenced vertices to correct" << std::endl;
			}
			return;
		}

		vertices2IndxMap_.clear();
		int counter = 0;
		for (const auto& [key, value] : pointOccuranceMap)
		{
			if (value == 0) { continue; }
			vertices2IndxMap_.emplace(key, counter);
			counter++;
		}

		updateIdx2VertMap();

		if (!isSilent_)
		{
			std::cout << "Succesfully corrected" << std::endl;
		}

	}

	void CityCollection::cullRepeatingVertices()
	{
		int maxPoolSize = 1000;
		std::vector<GeoObject*> processPool;
		processPool.reserve(maxPoolSize);
		std::mutex poolMutex;

		std::vector<std::thread> threadPool;
		threadPool.reserve(10);

		std::atomic<bool> terminateProcess = false;

		for (size_t i = 0; i < 10; i++)
		{
			threadPool.emplace_back([&]()
				{
					while (true)
					{
						GeoObject* currentGeoObject = nullptr;
						while (true)
						{
							poolMutex.lock();
							if (processPool.empty())
							{
								poolMutex.unlock();
								if (terminateProcess) { return; }
								std::this_thread::sleep_for(std::chrono::milliseconds(100));
								continue;
							}
							currentGeoObject = processPool.front();
							processPool.erase(processPool.begin());
							poolMutex.unlock();
							break;
						}
						cullRepeatingVertices(currentGeoObject);						
					}
				}
			);
		}


		for (auto obb = cityObjects_.begin(); obb != cityObjects_.end(); ++obb)
		{
			CityObject& currentCityObject = obb->second;

			if (!currentCityObject.hasGeo()) { continue; }

			std::vector<GeoObject*> curentGeoObjects = currentCityObject.getGeoObjectsPtr();

			for (size_t i = 0; i < curentGeoObjects.size(); i++)
			{
				while (true)
				{
					poolMutex.lock();
					if (processPool.size() > maxPoolSize)
					{
						poolMutex.unlock();
						std::this_thread::sleep_for(std::chrono::seconds(1));
						continue;
					}
					processPool.emplace_back(curentGeoObjects[i]);
					poolMutex.unlock();
					break;
				}
			}
		}
		terminateProcess = true;

		for (auto& thread : threadPool) {
			if (thread.joinable()) {
				thread.join();
			}
		}
		return;
	}

	void CityCollection::cullRepeatingVertices(GeoObject* geoObject)
	{
		json boundaries = geoObject->getBoundaries();
		std::string geoType = geoObject->getType();

		std::vector<int> eleminatedFace;
		cullRepeatingVerts(&boundaries, eleminatedFace);

		if (!eleminatedFace.empty())
		{
			std::vector<int> surfaceTypeValues;
			if (geoObject->getSurfaceTypeValues().is_null()) { return; }

			if (geoObject->getType() == "Solid")
			{
				surfaceTypeValues = geoObject->getSurfaceTypeValues()[0].get<std::vector<int>>();
			}
			else
			{
				surfaceTypeValues = geoObject->getSurfaceTypeValues().get<std::vector<int>>();
			}
			if (surfaceTypeValues.empty()) { return; }

			for (int elemFaceInd : eleminatedFace)
			{
				surfaceTypeValues.erase(surfaceTypeValues.begin() + elemFaceInd);
			}
			geoObject->setSurfaceTypeValues(surfaceTypeValues);
		}
		geoObject->setBoundaries(boundaries);
		return;
	}

	void CityCollection::cullCollapesedRings()
	{
		for (auto obb = cityObjects_.begin(); obb != cityObjects_.end(); ++obb)
		{
			CityObject currentCityObject = obb->second;

			if (!currentCityObject.hasGeo()) { continue; }

			std::vector<GeoObject*> curentGeoObjects = currentCityObject.getGeoObjectsPtr();

			for (size_t i = 0; i < curentGeoObjects.size(); i++)
			{
				GeoObject* currentGeoObject = curentGeoObjects[i];
				json boundaries = currentGeoObject->getBoundaries();
				std::string geoType = currentGeoObject->getType();

				std::vector<int> eleminatedFace;
				eliminateZeroAreaVerts(&boundaries, eleminatedFace);

				if (!eleminatedFace.empty())
				{
					std::vector<int> surfaceTypeValues;
					if (currentGeoObject->getType() == "Solid")
					{
						surfaceTypeValues = currentGeoObject->getSurfaceTypeValues()[0].get<std::vector<int>>();
					}
					else
					{
						surfaceTypeValues = currentGeoObject->getSurfaceTypeValues().get<std::vector<int>>();
					}
					if (surfaceTypeValues.empty()) { continue; }


					for (int elemFaceInd : eleminatedFace)
					{
						surfaceTypeValues.erase(surfaceTypeValues.begin() + elemFaceInd);
					}
					currentGeoObject->setSurfaceTypeValues(surfaceTypeValues);
				}

				currentGeoObject->setBoundaries(boundaries);
				cityObjects_[obb->first] = currentCityObject;
			
			}
		}
	}

	void CityCollection::CleanVertices()
	{
		cullDuplicatedVerices();
		cullRepeatingVertices();
		//cullCollapesedRings();
		cullUnreferencedVerices();
	}
	//*/
}
